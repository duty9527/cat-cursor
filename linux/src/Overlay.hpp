#pragma once

#include "Follower.hpp"
#include "Model.hpp"
#include "Powers.hpp"
#include "Renderer.hpp"
#include "System.hpp"

#include <QElapsedTimer>
#include <QImage>
#include <QMouseEvent>
#include <QOpenGLWindow>
#include <QRectF>
#include <QScreen>
#include <QTimer>
#include <QVector>
#include <functional>
#include <memory>
#include <vector>

namespace cat {

struct YarnState {
    bool present = false;
    bool grabbed = false;
    QPointF pos{0, 0};     // world Y-up
    QPointF vel{0, 0};     // world Y-up px/s
    QPointF lastPtr{0, 0}; // world Y-up
    double spin = 0.0;
    static constexpr double R = 17.0;

    bool moving() const { return present && (grabbed || std::hypot(vel.x(), vel.y()) > 3.0); }
    void toss(QPointF fromWorld);
    void remove();
    void grab();
    void release();
    void step(double dt, QPointF ptrWorld, bool held, const QVector<QRectF>& monitorRectsWorld);
};

class Overlay;

class OverlaySurface : public QOpenGLWindow {
    Q_OBJECT
public:
    OverlaySurface(Overlay* owner, QScreen* screen);
    ~OverlaySurface() override;

    QScreen* targetScreen() const { return scr; }
    void setMonitorWorldRect(const QRectF& r) { worldRect = r; }
    QRectF monitorWorldRect() const { return worldRect; }

    void updateInputRegion(const QRect& clickableLocalRect);
    void requestRepaint();

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;
    void exposeEvent(QExposeEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    void applyWaylandInputRegion();

    Overlay* owner = nullptr;
    QScreen* scr = nullptr;
    QRectF worldRect{0, -1080, 1920, 1080};
    GLRenderer gl;
    QRect lastInputRect;
    bool hasAppliedInputRegion = false;

    QImage fxBuf;
    QImage yarnBuf;
    double lastYarnSpin = -999.0;
    Look lastYarnLook = Look::Yarn;
};

class Overlay : public QObject {
    Q_OBJECT
public:
    explicit Overlay(Model* model, QObject* parent = nullptr);
    ~Overlay() override;

    void start();
    void stop();
    bool isRunning() const { return running; }

    void toggleYarn();
    bool hasYarn() const { return yarn.present; }
    bool hasEvdevAccess() const { return evdev.hasAccess(); }

    // Self-test hook: replaces real mouse input
    std::function<std::optional<MouseSample>(double)> script;

    Follower follower;
    Powers powers;
    YarnState yarn;

    // Shared render snapshot read by OverlaySurface::paintGL()
    Style currentStyle() const { return model->current(); }
    float currentAlpha() const { return float(fade * model->opacity); }
    double currentScaleK() const { return (model->size / 100.0) * follower.shrink; }
    const RigFrame& currentRig() const { return cachedRig; }
    const QVector<Spark>& currentSparks() const { return cachedSparks; }
    bool localYarnDragHeld = false;
    QPointF localYarnDragWorld{0, 0};

Q_SIGNALS:
    void yarnChanged(bool present);
    void scriptFinished();

private:
    void rebuildSurfaces();
    void syncMonitors();
    void tick();
    MouseSample sampleSystem();

    Model* model = nullptr;
    EvdevInput evdev;
    SystemVolume sysVol;
    std::vector<std::unique_ptr<OverlaySurface>> surfaces;
    QVector<QRectF> monitorWorldRects;

    QTimer frameTimer;
    QElapsedTimer clock;
    qint64 lastNs = 0;
    double slowAccum = 1.0;
    double fade = 1.0;
    double scriptT = 0.0;
    bool running = false;
    bool typingHidden = false;
    bool away = false;
    QPointF lastWorldPtr{500, -500};

    RigFrame cachedRig;
    QVector<Spark> cachedSparks;
};

} // namespace cat
