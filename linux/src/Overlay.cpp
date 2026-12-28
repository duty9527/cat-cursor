#include "Overlay.hpp"
#include "Effects.hpp"
#include "Rig.hpp"
#include "Still.hpp"

#include <LayerShellQt/Window>
#include <QCursor>
#include <QDateTime>
#include <QDebug>
#include <QGuiApplication>
#include <QOpenGLExtraFunctions>
#include <QPainter>
#include <QSurfaceFormat>
#include <QtGui/qguiapplication_platform.h>
#include <QtGui/qpa/qplatformwindow_p.h>
#include <wayland-client.h>

namespace cat {

// ---------------- YarnState ----------------

void YarnState::toss(QPointF fromWorld) {
    present = true;
    grabbed = false;
    pos = fromWorld;
    lastPtr = fromWorld;
    vel = QPointF(randDouble(380.0, 620.0) * (randBool() ? 1.0 : -1.0),
                  randDouble(-300.0, 300.0));
}

void YarnState::remove() {
    present = false;
    grabbed = false;
    vel = {0, 0};
}

void YarnState::grab() {
    if (!present) return;
    grabbed = true;
    vel = {0, 0};
}

void YarnState::release() {
    if (!grabbed) return;
    grabbed = false;
    double s = std::hypot(vel.x(), vel.y());
    if (s > 1600.0) {
        vel.rx() *= 1600.0 / s;
        vel.ry() *= 1600.0 / s;
    }
}

void YarnState::step(double dt, QPointF ptrWorld, bool held, const QVector<QRectF>& monitorRectsWorld) {
    if (!present) return;
    double invDt = 1.0 / std::max(dt, 0.001);
    QPointF pv((ptrWorld.x() - lastPtr.x()) * invDt, (ptrWorld.y() - lastPtr.y()) * invDt);
    lastPtr = ptrWorld;

    if (grabbed) {
        if (held) {
            vel.rx() += (pv.x() - vel.x()) * 0.35;
            vel.ry() += (pv.y() - vel.y()) * 0.35;
            spin -= (ptrWorld.x() - pos.x()) / R;
            pos = ptrWorld;
        } else {
            release();
        }
    } else {
        double ox = pos.x() - ptrWorld.x(), oy = pos.y() - ptrWorld.y();
        double dd = std::hypot(ox, oy), sp = std::hypot(pv.x(), pv.y());
        if (!held && dd < R + 4.0 && sp > 420.0) {
            double n = std::max(dd, 1.0), push = std::min(700.0, sp * 0.45);
            vel = QPointF(ox / n * push * 0.4 + pv.x() / sp * push,
                          oy / n * push * 0.4 + pv.y() / sp * push);
        }
        pos.rx() += vel.x() * dt;
        pos.ry() += vel.y() * dt;
        spin -= vel.x() * dt / R;
        double f = std::exp(-1.5 * dt);
        vel.rx() *= f;
        vel.ry() *= f;
        if (std::hypot(vel.x(), vel.y()) < 3.0) vel = {0, 0};

        // Bounce inside nearest monitor rect (world Y-up)
        QRectF scr(0, -1080, 1920, 1080);
        if (!monitorRectsWorld.isEmpty()) {
            bool found = false;
            for (const auto& r : monitorRectsWorld) {
                if (r.contains(pos)) { scr = r; found = true; break; }
            }
            if (!found) {
                double bestD = 1e18;
                for (const auto& r : monitorRectsWorld) {
                    QPointF c = r.center();
                    double d = std::hypot(c.x() - pos.x(), c.y() - pos.y());
                    if (d < bestD) { bestD = d; scr = r; }
                }
            }
        }
        QRectF b = scr.adjusted(R, R, -R, -R);
        if (pos.x() < b.left()) { pos.setX(b.left()); vel.setX(std::abs(vel.x()) * 0.7); }
        if (pos.x() > b.right()) { pos.setX(b.right()); vel.setX(-std::abs(vel.x()) * 0.7); }
        if (pos.y() < b.top()) { pos.setY(b.top()); vel.setY(std::abs(vel.y()) * 0.7); }
        if (pos.y() > b.bottom()) { pos.setY(b.bottom()); vel.setY(-std::abs(vel.y()) * 0.7); }
    }
}

// ---------------- OverlaySurface ----------------

OverlaySurface::OverlaySurface(Overlay* owner_, QScreen* screen_)
    : QOpenGLWindow(QOpenGLWindow::NoPartialUpdate), owner(owner_), scr(screen_) {
    QSurfaceFormat fmt;
    fmt.setAlphaBufferSize(8);
    fmt.setDepthBufferSize(0);
    fmt.setStencilBufferSize(0);
    fmt.setSwapInterval(0);
    setFormat(fmt);

    setFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus);
    setScreen(scr);

    if (auto* lsw = LayerShellQt::Window::get(this)) {
        lsw->setLayer(LayerShellQt::Window::LayerOverlay);
        lsw->setAnchors(LayerShellQt::Window::Anchors(
            LayerShellQt::Window::AnchorTop |
            LayerShellQt::Window::AnchorBottom |
            LayerShellQt::Window::AnchorLeft |
            LayerShellQt::Window::AnchorRight));
        lsw->setExclusiveZone(-1);
        lsw->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        lsw->setActivateOnShow(false);
        lsw->setScope("cat-cursor-overlay");
        lsw->setScreen(scr);
    }

    if (auto* wlWin = nativeInterface<QNativeInterface::Private::QWaylandWindow>()) {
        connect(wlWin, &QNativeInterface::Private::QWaylandWindow::surfaceCreated, this, [this]() {
            hasAppliedInputRegion = false;
            applyWaylandInputRegion();
        });
    }
}

OverlaySurface::~OverlaySurface() {
    if (context() && isExposed()) {
        makeCurrent();
        gl.destroy();
        doneCurrent();
    }
}

void OverlaySurface::initializeGL() {
    gl.init(context());
}

void OverlaySurface::resizeGL(int, int) {
    applyWaylandInputRegion();
}

void OverlaySurface::exposeEvent(QExposeEvent* e) {
    QOpenGLWindow::exposeEvent(e);
    if (isExposed()) {
        applyWaylandInputRegion();
        update();
    }
}

void OverlaySurface::updateInputRegion(const QRect& clickableLocalRect) {
    if (hasAppliedInputRegion && clickableLocalRect == lastInputRect) return;
    lastInputRect = clickableLocalRect;
    applyWaylandInputRegion();
}

void OverlaySurface::applyWaylandInputRegion() {
    auto* wlApp = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    auto* wlWin = nativeInterface<QNativeInterface::Private::QWaylandWindow>();
    if (!wlApp || !wlWin) return;
    wl_compositor* comp = wlApp->compositor();
    wl_surface* surf = wlWin->surface();
    if (!comp || !surf) return;

    wl_region* reg = wl_compositor_create_region(comp);
    if (lastInputRect.isValid() && !lastInputRect.isEmpty()) {
        wl_region_add(reg, lastInputRect.x(), lastInputRect.y(), lastInputRect.width(), lastInputRect.height());
    }
    wl_surface_set_input_region(surf, reg);
    wl_region_destroy(reg);
    wl_surface_commit(surf);
    hasAppliedInputRegion = true;
}

void OverlaySurface::requestRepaint() {
    if (isExposed()) update();
}

void OverlaySurface::mousePressEvent(QMouseEvent* e) {
    if (!owner || !owner->yarn.present) return;
    if (e->button() == Qt::RightButton) {
        owner->yarn.remove();
        owner->localYarnDragHeld = false;
        Q_EMIT owner->yarnChanged(false);
        return;
    }
    if (e->button() == Qt::LeftButton) {
        QPointF local = e->position();
        QPointF world(worldRect.x() + local.x(), worldRect.bottom() - local.y());
        if (std::hypot(world.x() - owner->yarn.pos.x(), world.y() - owner->yarn.pos.y()) < 26.0) {
            owner->yarn.grab();
            owner->localYarnDragHeld = true;
            owner->localYarnDragWorld = world;
        }
    }
}

void OverlaySurface::mouseMoveEvent(QMouseEvent* e) {
    if (!owner || !owner->localYarnDragHeld) return;
    QPointF local = e->position();
    owner->localYarnDragWorld = QPointF(worldRect.x() + local.x(), worldRect.bottom() - local.y());
}

void OverlaySurface::mouseReleaseEvent(QMouseEvent* e) {
    if (!owner) return;
    if (e->button() == Qt::LeftButton && owner->localYarnDragHeld) {
        owner->localYarnDragHeld = false;
        owner->yarn.release();
    }
}

void OverlaySurface::paintGL() {
    auto* f = context()->extraFunctions();
    qreal dpr = devicePixelRatio();
    int fbW = std::max(1, int(std::lround(width() * dpr)));
    int fbH = std::max(1, int(std::lround(height() * dpr)));

    f->glViewport(0, 0, fbW, fbH);
    f->glClearColor(0.f, 0.f, 0.f, 0.f);
    f->glClear(GL_COLOR_BUFFER_BIT);

    if (!owner || !gl.isReady()) return;

    double sx = double(fbW) / std::max(1.0, worldRect.width());
    double sy = double(fbH) / std::max(1.0, worldRect.height());
    float alpha = owner->currentAlpha();

    // 1. Superhero sparks behind the cat
    const auto& sparks = owner->currentSparks();
    if (!sparks.isEmpty() && alpha > 0.01f) {
        gl.drawSparks(sparks, worldRect, fbW, fbH, alpha);
    }

    // 2. Yarn ball
    if (owner->yarn.present) {
        QRectF yarnWorld(owner->yarn.pos.x() - 32.0, owner->yarn.pos.y() - 32.0, 64.0, 64.0);
        if (yarnWorld.intersects(worldRect)) {
            int yPx = std::max(64, int(std::lround(64.0 * sx)));
            if (yarnBuf.width() != yPx || std::abs(lastYarnSpin - owner->yarn.spin) > 0.002 || lastYarnLook != g_lookNow) {
                yarnBuf = QImage(yPx, yPx, QImage::Format_RGBA8888_Premultiplied);
                yarnBuf.fill(Qt::transparent);
                QPainter p(&yarnBuf);
                p.setRenderHint(QPainter::Antialiasing, true);
                p.translate(0, yPx);
                p.scale(double(yPx) / 64.0, -double(yPx) / 64.0);
                Effects::drawYarnBall(p, float(owner->yarn.spin));
                lastYarnSpin = owner->yarn.spin;
                lastYarnLook = g_lookNow;
            }
            float bx = float((yarnWorld.x() - worldRect.x()) * sx);
            float by = float((yarnWorld.y() - worldRect.y()) * sy);
            gl.drawImage(yarnBuf, bx, by, float(64.0 * sx), float(64.0 * sy), fbW, fbH, 1.f);
        }
    }

    // 3. Cat / Sticker + Effects
    if (alpha > 0.01f) {
        Style s = owner->currentStyle();
        const auto& anim = owner->follower.anim;
        double q = owner->currentScaleK();
        double cw = CANVAS_W * q, ch = CANVAS_H * q;
        double ox = owner->follower.pos.x() - ORIGIN_U.x * q;
        double oy = owner->follower.pos.y() - ORIGIN_U.y * q;
        QRectF catWorld(ox, oy, cw, ch);

        if (catWorld.intersects(worldRect)) {
            int vpX = int(std::lround((ox - worldRect.x()) * sx));
            int vpY = int(std::lround((oy - worldRect.y()) * sy));
            int vpW = std::max(1, int(std::lround(cw * sx)));
            int vpH = std::max(1, int(std::lround(ch * sy)));

            bool pic = (s.animal == Animal::Picture);
            bool needFx = pic || Effects::active(anim);
            bool fxBehind = (!pic && anim.act == Act::Play && std::sin(anim.heading) > 0.1f);

            auto drawFxLayer = [&]() {
                if (!needFx) return;
                if (fxBuf.width() != vpW || fxBuf.height() != vpH) {
                    fxBuf = QImage(vpW, vpH, QImage::Format_RGBA8888_Premultiplied);
                }
                fxBuf.fill(Qt::transparent);
                QPainter p(&fxBuf);
                p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
                p.translate(0, vpH);
                p.scale(double(vpW) / CANVAS_W, -double(vpH) / CANVAS_H);
                if (pic) Effects::drawSticker(p, anim, s);
                if (Effects::active(anim)) Effects::draw(p, anim, owner->currentRig(), s, false);
                p.end();
                gl.drawImage(fxBuf, float(vpX), float(vpY), float(vpW), float(vpH), fbW, fbH, alpha);
            };

            if (fxBehind) drawFxLayer();
            if (!pic) gl.drawCat(owner->currentRig(), vpX, vpY, vpW, vpH, float(q * sx), {0.f, 0.f}, alpha);
            if (!fxBehind) drawFxLayer();
        }
    }
}

// ---------------- Overlay ----------------

Overlay::Overlay(Model* model_, QObject* parent) : QObject(parent), model(model_) {
    frameTimer.setTimerType(Qt::PreciseTimer);
    connect(&frameTimer, &QTimer::timeout, this, &Overlay::tick);

    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen*) {
        if (running) rebuildSurfaces();
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen*) {
        if (running) rebuildSurfaces();
    });
}

Overlay::~Overlay() {
    stop();
}

void Overlay::syncMonitors() {
    monitorWorldRects.clear();
    QVector<MonitorInfo> hMons = HyprlandIPC::instance().monitors();
    for (auto& surf : surfaces) {
        QScreen* s = surf->targetScreen();
        QRect g = s->geometry();
        QRectF wr(g.x(), -(g.y() + g.height()), g.width(), g.height());
        for (const auto& hm : hMons) {
            if (hm.name == s->name()) {
                wr = QRectF(hm.x, -(hm.y + hm.height), hm.width, hm.height);
                break;
            }
        }
        surf->setMonitorWorldRect(wr);
        monitorWorldRects.push_back(wr);
    }
}

void Overlay::rebuildSurfaces() {
    surfaces.clear();
    for (QScreen* s : QGuiApplication::screens()) {
        auto surf = std::make_unique<OverlaySurface>(this, s);
        surf->show();
        surfaces.push_back(std::move(surf));
    }
    syncMonitors();
}

void Overlay::start() {
    if (running) return;
    running = true;
    slowAccum = 1.0;
    scriptT = 0.0;
    typingHidden = false;
    away = false;
    fade = 1.0;

    HyprlandIPC::instance().startEventWatcher();
    evdev.start();
    sysVol.start();

    if (auto p = HyprlandIPC::instance().cursorPos()) {
        lastWorldPtr = QPointF(p->x(), -p->y());
    } else {
        QPoint gp = QCursor::pos();
        lastWorldPtr = QPointF(gp.x(), -gp.y());
    }
    follower.jump(QPointF(lastWorldPtr.x() + 60.0, lastWorldPtr.y() + 30.0));

    rebuildSurfaces();
    clock.start();
    lastNs = clock.nsecsElapsed();
    frameTimer.start(16);
}

void Overlay::stop() {
    if (!running) return;
    running = false;
    frameTimer.stop();
    evdev.stop();
    sysVol.stop();
    HyprlandIPC::instance().stopEventWatcher();
    powers.clear();
    yarn.remove();
    localYarnDragHeld = false;
    Q_EMIT yarnChanged(false);
    surfaces.clear();
    SystemPointer::instance().restore();
}

void Overlay::toggleYarn() {
    if (!running) return;
    if (yarn.present) {
        yarn.remove();
        localYarnDragHeld = false;
        Q_EMIT yarnChanged(false);
    } else {
        yarn.toss(lastWorldPtr);
        Q_EMIT yarnChanged(true);
    }
}

MouseSample Overlay::sampleSystem() {
    MouseSample m;
    if (auto p = HyprlandIPC::instance().cursorPos()) {
        lastWorldPtr = QPointF(p->x(), -p->y());
    }
    m.p = lastWorldPtr;

    EvdevSnapshot ev = evdev.drain();
    m.left = ev.leftHeld || localYarnDragHeld;
    m.right = ev.rightHeld;
    m.other = ev.otherHeld;
    m.leftClicks = ev.leftClicks;
    m.rightClicks = ev.rightClicks;
    m.otherClicks = ev.otherClicks;
    m.scroll = ev.scroll;
    m.typed = ev.typed;
    m.volume = sysVol.takeChangedEvent();
    m.small = HyprlandIPC::instance().isMenuOrLayerOpen();
    m.busy = QDateTime::currentMSecsSinceEpoch() < HyprlandIPC::instance().busyUntilMs();
    return m;
}

void Overlay::tick() {
    if (!running) return;
    qint64 nowNs = clock.nsecsElapsed();
    double dt = std::clamp(double(nowNs - lastNs) / 1e9, 0.001, 0.05);
    lastNs = nowNs;
    slowAccum += dt;

    if (slowAccum > 0.25) {
        slowAccum = 0.0;
        if (!script) {
            away = HyprlandIPC::instance().isFullscreen();
            syncMonitors();
        }
    }

    MouseSample m;
    if (script) {
        scriptT += dt;
        auto opt = script(scriptT);
        if (!opt) {
            script = nullptr;
            Q_EMIT scriptFinished();
            return;
        }
        m = *opt;
    } else {
        m = sampleSystem();
    }

    if (m.typed && model->hideTyping && !script && follower.idle > 0.3) {
        typingHidden = true;
    }

    double k = model->size / 100.0;
    follower.size = k;
    follower.allowSleep = model->naps;
    follower.toy = model->toy;
    QPointF wasP = follower.pos;
    follower.step(dt, m);

    if (!script && follower.cue.has_value()) {
        model->playSound(*follower.cue);
    }
    if (follower.idle < 0.05 || (follower.calm > 30.0 && follower.anim.act == Act::Play)) {
        typingHidden = false;
    }

    // Cursor replacement (automatically restored when away/fullscreen or turned off)
    if (!script) {
        if (model->hidePointer && !away) {
            SystemPointer::instance().apply(true, model->showDot && !typingHidden);
        } else {
            SystemPointer::instance().restore();
        }
    }

    fade += (((typingHidden || away) ? 0.0 : 1.0) - fade) * (1.0 - std::exp(-10.0 * dt));

    Style s = model->current();
    const auto& a = follower.anim;
    double q = k * follower.shrink;
    cachedRig = buildRig(a.pose, s, a.heading + a.spin(), a.eyes(),
                         a.act == Act::Loading ? frac(a.time * 1.1f) : -1.f,
                         a.time, 1.f, a.wind);

    double h = a.heading;
    QPointF pawWorld(follower.pos.x() + std::cos(h) * 33.0 * q,
                     follower.pos.y() + std::sin(h) * 33.0 * 0.42 * q);
    powers.step(dt, s.animal == Animal::Picture ? Power::None : s.power, s,
                follower.pos, q, a.act, follower.cue, pawWorld, {0, 0},
                fade * model->opacity < 0.5);
    cachedSparks = powers.empty() ? QVector<Spark>{} : powers.sparks(s, q);

    QPointF yarnPtr = localYarnDragHeld ? localYarnDragWorld : m.p;
    yarn.step(dt, yarnPtr, m.left, monitorWorldRects);

    // Update per-monitor input region (empty unless yarn ball is on that monitor) & repaint
    for (auto& surf : surfaces) {
        QRect clickRect;
        if (yarn.present) {
            QRectF wr = surf->monitorWorldRect();
            if (wr.contains(yarn.pos)) {
                int lx = int(std::lround(yarn.pos.x() - wr.x()));
                int ly = int(std::lround(wr.bottom() - yarn.pos.y()));
                clickRect = QRect(lx - 24, ly - 24, 48, 48);
            }
        }
        surf->updateInputRegion(clickRect);
        surf->requestRepaint();
    }

    // Adaptive FPS to save CPU/GPU when resting
    bool quiet = follower.idle > 1.5 &&
                 std::hypot(follower.pos.x() - wasP.x(), follower.pos.y() - wasP.y()) < 0.05 &&
                 !yarn.moving() && powers.empty() && a.act != Act::Play;
    int wantMs = 16;
    if ((a.act == Act::Sleep && follower.idle > 45.0) || fade < 0.01) wantMs = 66;
    else if (quiet) wantMs = 33;
    if (frameTimer.interval() != wantMs) frameTimer.setInterval(wantMs);
}

} // namespace cat
