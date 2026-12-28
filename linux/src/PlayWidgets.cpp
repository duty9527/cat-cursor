#include "PlayWidgets.hpp"
#include "Lang.hpp"

#include <QColorDialog>
#include <QConicalGradient>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QVBoxLayout>

namespace cat {

void drawCatFace(QPainter& c, qreal cx, qreal cy, qreal z, const Style& s) {
    c.save();
    c.translate(cx, cy);
    c.scale(z, z);
    QPainterPath ears;
    ears.moveTo(-17, -2); ears.lineTo(-14, -23); ears.lineTo(-3, -13);
    ears.lineTo(3, -13); ears.lineTo(14, -23); ears.lineTo(17, -2);
    ears.closeSubpath();
    QPainterPath oval; oval.addEllipse(QRectF(-18, -15, 36, 30));

    QColor fur = hexColor(s.fur);
    c.setBrush(Qt::NoBrush);
    c.setPen(QPen(QColor(0, 0, 0, 56), 5.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    c.drawPath(ears);
    c.setPen(QPen(QColor(0, 0, 0, 56), 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    c.drawPath(oval);
    c.setPen(QPen(fur, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    c.drawPath(ears);
    c.setPen(Qt::NoPen);
    c.setBrush(fur);
    c.drawPath(ears);
    c.drawPath(oval);

    for (qreal m : {-7.5, 7.5}) {
        c.setBrush(hexColor(s.eye));
        c.drawEllipse(QRectF(m - 4.5, -4.5, 9.0, 9.0));
        c.setBrush(hexColor(s.pupil));
        c.drawEllipse(QRectF(m - 2.8, -2.8, 5.6, 5.6));
    }
    c.restore();
}

void drawBit(QPainter& c, Bit bit, qreal side, qreal f, const Style& s) {
    c.save();
    c.scale(side / 52.0, side / 52.0);
    QColor fur = hexColor(s.fur), two = hexColor(s.fur2), dark = hexColor(s.pupil), rim(0, 0, 0, 51);
    auto oval = [](qreal x, qreal y, qreal rx, qreal ry) {
        QPainterPath p; p.addEllipse(QRectF(x - rx, y - ry, rx * 2, ry * 2)); return p;
    };
    auto poly = [](const QVector<QPointF>& pts) {
        QPainterPath p;
        if (!pts.isEmpty()) { p.moveTo(pts[0]); for (int i = 1; i < pts.size(); ++i) p.lineTo(pts[i]); p.closeSubpath(); }
        return p;
    };
    auto stroke = [&](const QPainterPath& p, const QColor& k, qreal w) {
        c.setBrush(Qt::NoBrush);
        c.setPen(QPen(k, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        c.drawPath(p);
    };
    auto fillStroke = [&](const QPainterPath& p, const QColor& fillC, qreal rimW = 1.0) {
        c.setPen(Qt::NoPen); c.setBrush(fillC); c.drawPath(p);
        if (rimW > 0) stroke(p, rim, rimW);
    };
    auto paw = [&](qreal z, const QColor& k) {
        c.save(); c.translate(26, 27); c.scale(z, z);
        const qreal pads[5][4] = {{0, 7, 13, 10.5}, {-15, -4, 4.8, 6.5}, {-5.5, -12, 4.8, 6.5}, {5.5, -12, 4.8, 6.5}, {15, -4, 4.8, 6.5}};
        for (const auto& d : pads) fillStroke(oval(d[0], d[1], d[2], d[3]), k, 1.0);
        c.restore();
    };

    switch (bit) {
    case Bit::EyeSize: {
        qreal r = 8.0 + 13.0 * f;
        fillStroke(oval(26, 26, r, r), hexColor(s.eye), 1.5);
        c.setPen(Qt::NoPen); c.setBrush(dark); c.drawPath(oval(26, 26, r * 0.6, r * 0.6));
        c.setBrush(Qt::white); c.drawPath(oval(28 + 3 * f, 23 - 3 * f, 2 + 2 * f, 2 + 2 * f));
        break;
    }
    case Bit::PupilSize:
        fillStroke(oval(26, 26, 20, 20), hexColor(s.eye), 1.5);
        c.setPen(Qt::NoPen); c.setBrush(dark); c.drawPath(oval(26, 26, 3 + 13 * f, 16));
        c.setBrush(Qt::white); c.drawPath(oval(31, 19, 3.5, 3.5));
        break;
    case Bit::Body: {
        QPainterPath p; p.addRoundedRect(QRectF(16 - 10 * f, 13, 20 + 20 * f, 26), 13, 13);
        for (qreal x : {20 - 6 * f, 32 + 6 * f}) fillStroke(oval(x, 39, 4.5, 4.5), two, 1.0);
        fillStroke(p, fur, 1.0);
        break;
    }
    case Bit::Head: drawCatFace(c, 26, 29, 0.62 + 0.5 * f, s); break;
    case Bit::Ears: {
        qreal t = 30.0 - 25.0 * f;
        for (qreal x : {14.0, 38.0}) {
            auto e = poly({{x - 9, 42}, {x, t}, {x + 9, 42}});
            stroke(e, rim, 6.0); stroke(e, fur, 4.0);
            c.setPen(Qt::NoPen); c.setBrush(fur); c.drawPath(e);
            c.setBrush(hexColor(s.inner)); c.drawPath(poly({{x - 4, 40}, {x, t + 10}, {x + 4, 40}}));
        }
        break;
    }
    case Bit::Tail: {
        QPainterPath p; p.moveTo(10, 42); p.cubicTo(14 + 22 * f, 46, 22 + 22 * f, 40 - 10 * f, 18 + 18 * f, 34 - 26 * f);
        stroke(p, rim, 9.5); stroke(p, fur, 8.0);
        break;
    }
    case Bit::Fluff: {
        QPainterPath p; p.moveTo(13, 40); p.cubicTo(32, 43, 39, 30, 32, 15);
        stroke(p, rim, 6.5 + 17 * f); stroke(p, fur, 5 + 17 * f);
        QPainterPath tip; tip.moveTo(33, 18); tip.lineTo(32, 14);
        stroke(tip, two, 3 + 14 * f);
        break;
    }
    case Bit::Edge: {
        qreal r = 13 + 4 * f;
        stroke(oval(26, 26, r, r), QColor(0, 0, 0, 56), 2.5 + 8 * f);
        stroke(oval(26, 26, r, r), hexColor(s.outline), 1 + 8 * f);
        c.setPen(Qt::NoPen); c.setBrush(fur); c.drawPath(oval(26, 26, 12, 12));
        break;
    }
    case Bit::Size: paw(0.45 + 0.6 * f, fur); break;
    case Bit::Opacity: c.setOpacity(c.opacity() * (0.15 + 0.85 * f)); paw(0.95, fur); break;
    case Bit::Volume:
        c.setPen(Qt::NoPen); c.setBrush(dark); c.drawPath(oval(14, 26, 4 + 3 * f, 4 + 3 * f));
        for (int i = 0; i < 3; ++i) {
            qreal x = 23 + i * 7, h = 7 + i * 4;
            QPainterPath q; q.moveTo(x, 26 - h); q.quadTo(x + 7, 26, x, 26 + h);
            QColor col = dark; col.setAlphaF(f > i * 0.33 ? 1.0 : 0.15);
            stroke(q, col, 4.0);
        }
        break;
    case Bit::Coat: {
        QPainterPath p; p.addRoundedRect(QRectF(8, 11, 36, 30), 12, 12);
        fillStroke(p, fur, 1.0);
        c.save(); c.setClipPath(p);
        for (qreal x : {17.0, 26.0, 35.0}) {
            QPainterPath st; st.moveTo(x + 3, 9); st.quadTo(x - 4, 20, x + 1, 30);
            stroke(st, two, 4.5);
        }
        c.restore();
        break;
    }
    case Bit::Extras: {
        QColor k = hexColor(s.accessoryColor);
        auto b = poly({{26, 26}, {8, 15}, {8, 37}}), d = poly({{26, 26}, {44, 15}, {44, 37}});
        for (const auto& pp : {b, d}) { stroke(pp, rim, 6); stroke(pp, k, 4); c.setPen(Qt::NoPen); c.setBrush(k); c.drawPath(pp); }
        c.setPen(Qt::NoPen); c.setBrush(k); c.drawPath(oval(26, 26, 6, 6));
        stroke(oval(26, 26, 6, 6), QColor(0, 0, 0, 90), 1.5);
        break;
    }
    }
    c.restore();
}

void drawYarnIcon(QPainter& c, QPointF at, qreal r, const QColor& color, qreal turnDeg) {
    c.save();
    c.translate(at);
    c.rotate(turnDeg);
    c.scale(r / 21.0, r / 21.0);
    QPainterPath o; o.addEllipse(QRectF(-21, -21, 42, 42));
    c.setPen(Qt::NoPen); c.setBrush(color); c.drawPath(o);
    c.setBrush(Qt::NoBrush); c.setPen(QPen(QColor(0, 0, 0, 46), 1.0)); c.drawPath(o);
    c.setClipPath(o);
    auto arc = [&](QPointF a, QPointF b, QPointF d, const QColor& k) {
        QPainterPath p; p.moveTo(a); p.quadTo(b, d);
        c.setPen(QPen(k, 2.2, Qt::SolidLine, Qt::RoundCap)); c.drawPath(p);
    };
    arc({-6, 20}, {-14, 2}, {-2, -20}, QColor(0, 0, 0, 56));
    arc({5, 20}, {-2, 2}, {9, -18}, QColor(0, 0, 0, 56));
    arc({-18, -8}, {2, -18}, {18, -4}, QColor(255, 255, 255, 140));
    arc({-20, 1}, {2, -11}, {21, 4}, QColor(255, 255, 255, 140));
    arc({-17, 10}, {2, -2}, {18, 11}, QColor(255, 255, 255, 140));
    c.restore();
}

QPixmap renderBitPixmap(Bit bit, int side, qreal f, const Style& s) {
    QImage img(side * 2, side * 2, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(2.0, 2.0);
    drawBit(p, bit, side, f, s);
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(2.0);
    return pm;
}

QPixmap renderYarnPixmap(int side, const QColor& color) {
    QImage img(side * 2, side * 2, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(2.0, 2.0);
    drawYarnIcon(p, {side * 0.5, side * 0.5}, side * 0.5 - 1.0, color, 0);
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(2.0);
    return pm;
}

QPixmap renderPowerSymbol(Power pw, int side, const QColor& tint) {
    QImage img(side * 2, side * 2, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(2.0 * side / 38.0, 2.0 * side / 38.0);
    QColor strokeC(0, 0, 0, 90);
    auto fillPath = [&](const QPainterPath& path) {
        p.setPen(QPen(strokeC, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(tint);
        p.drawPath(path);
    };
    switch (pw) {
    case Power::None:
        p.setPen(QPen(tint, 2.4, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QRectF(9, 9, 20, 20));
        p.drawLine(QPointF(12, 26), QPointF(26, 12));
        break;
    case Power::Lightning: {
        QPainterPath path;
        path.moveTo(22, 5); path.lineTo(10, 20); path.lineTo(18, 20);
        path.lineTo(15, 33); path.lineTo(28, 17); path.lineTo(20, 17); path.closeSubpath();
        fillPath(path);
        break;
    }
    case Power::Fire: {
        QPainterPath path;
        path.moveTo(19, 5);
        path.cubicTo(27, 13, 29, 21, 25, 29);
        path.cubicTo(22, 33, 15, 33, 12, 28);
        path.cubicTo(9, 22, 13, 15, 16, 12);
        path.cubicTo(15, 16, 17, 17, 19, 5);
        fillPath(path);
        break;
    }
    case Power::Ice:
        p.setPen(QPen(tint, 2.4, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 6; ++i) {
            qreal a = i * PI / 3.0;
            QPointF c(19, 19), e(19 + std::cos(a) * 12, 19 + std::sin(a) * 12);
            p.drawLine(c, e);
        }
        break;
    case Power::Quake: {
        QPainterPath path;
        path.moveTo(5, 29); path.lineTo(14, 12); path.lineTo(20, 22);
        path.lineTo(25, 15); path.lineTo(33, 29); path.closeSubpath();
        fillPath(path);
        break;
    }
    case Power::Shadow: {
        QPainterPath path;
        path.addEllipse(QRectF(8, 17, 13, 12));
        path.addEllipse(QRectF(14, 12, 14, 15));
        path.addEllipse(QRectF(21, 18, 10, 11));
        fillPath(path.simplified());
        break;
    }
    case Power::Stars: {
        QPainterPath path;
        for (int i = 0; i < 8; ++i) {
            qreal a = i * PI / 4.0;
            qreal r = (i % 2 == 0) ? 13.0 : 4.2;
            QPointF pt(19 + std::cos(a) * r, 19 + std::sin(a) * r);
            if (i == 0) path.moveTo(pt); else path.lineTo(pt);
        }
        path.closeSubpath();
        fillPath(path);
        break;
    }
    }
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(2.0);
    return pm;
}

// ---------------- PillButton ----------------

PillButton::PillButton(const QString& text, QWidget* parent) : QPushButton(text, parent) {
    setCursor(Qt::PointingHandCursor);
    setFlat(true);
    setFixedHeight(28);
}

void PillButton::setLookStyle(Look look, bool active, const QColor& customFill) {
    auto pal = lookPalette(look);
    QColor bg = active ? pal.accent() : (customFill.isValid() ? customFill : pal.card());
    QColor fg = active ? pal.ink : QColor(Qt::black);
    QColor hoverBg = bg.darker(106);
    setStyleSheet(QString(
        "QPushButton { background: rgba(%1,%2,%3,%4); color: %5; border: none; border-radius: 14px;"
        " padding: 0 12px; font-size: 12px; font-weight: %6; }"
        "QPushButton:hover { background: rgba(%7,%8,%9,%4); }"
        "QPushButton:disabled { opacity: 0.45; color: rgba(0,0,0,100); }")
        .arg(bg.red()).arg(bg.green()).arg(bg.blue()).arg(bg.alpha())
        .arg(fg.name()).arg(active ? "600" : "500")
        .arg(hoverBg.red()).arg(hoverBg.green()).arg(hoverBg.blue()));
}

// ---------------- PlaySlider ----------------

PlaySlider::PlaySlider(const QString& label, Bit part_, double minVal, double maxVal, double v, QWidget* parent)
    : QWidget(parent), labelText(label), part(part_), minV(minVal), maxV(maxVal), val(v) {
    setFixedHeight(58);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    wobbleTimer.setInterval(16);
    connect(&wobbleTimer, &QTimer::timeout, this, [this]() {
        if (wobbleClock.elapsed() > 1400) {
            wobbleLive = false;
            wobbleTimer.stop();
        }
        update();
    });
}

void PlaySlider::setVisuals(Look l, const Style& s) {
    look = l; style = s; update();
}

void PlaySlider::setValue(double v) {
    double nv = std::clamp(v, minV, maxV);
    if (std::abs(nv - val) < 1e-6) return;
    double oldF = fracVal();
    val = nv;
    double newF = fracVal();
    if (look == Look::Yarn) {
        double t = wobbleLive ? double(wobbleClock.elapsed()) / 1000.0 : 10.0;
        double left = wobbleLive ? wobblePush * std::exp(-t * 3.6) : 0.0;
        wobblePush = std::clamp(left + (newF - oldF) * 5.0, -1.0, 1.0);
        wobbleClock.start();
        wobbleLive = true;
        if (!wobbleTimer.isActive()) wobbleTimer.start();
    }
    update();
}

double PlaySlider::fracVal() const {
    if (maxV <= minV) return 0.0;
    return std::clamp((val - minV) / (maxV - minV), 0.0, 1.0);
}

void PlaySlider::setFromX(double x) {
    double R = (look == Look::Yarn) ? 18.0 : 20.0;
    double run = std::max(1.0, width() - 2.0 * R);
    double f = std::clamp((x - grabOffset - R) / run, 0.0, 1.0);
    double nv = minV + f * (maxV - minV);
    if (std::abs(nv - val) > 1e-6) {
        setValue(nv);
        Q_EMIT valueChanged(val);
    }
}

void PlaySlider::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    if (!isEnabled()) g.setOpacity(0.45);

    QFont tf = font();
    tf.setPixelSize(12);
    tf.setWeight(QFont::DemiBold);
    g.setFont(tf);
    g.setPen(Qt::black);
    g.drawText(QRectF(0, 0, width(), 18), Qt::AlignLeft | Qt::AlignVCenter, labelText);

    double top = 18.0, H = 40.0;
    double f = fracVal();
    double R = (look == Look::Yarn) ? 18.0 : 20.0;
    double run = std::max(1.0, width() - 2.0 * R);
    auto pal = lookPalette(look);

    if (look == Look::Yarn) {
        double t = wobbleLive ? double(wobbleClock.elapsed()) / 1000.0 : 0.0;
        double w = wobbleLive ? wobblePush * std::exp(-t * 3.6) * std::cos(t * 26.0) : 0.0;
        double x = R + f * run;
        double y = top + H * 0.5 + 7.0;
        int n = std::max(1, int(std::lround(x / 20.0)));

        QPen dashPen(hexColor("D9C6B1"), 3.0, Qt::CustomDashLine, Qt::RoundCap);
        dashPen.setDashPattern({1.0, 3.0});
        g.setPen(dashPen);
        g.drawLine(QPointF(x, y), QPointF(width() - 4.0, y));

        QPainterPath strand;
        strand.moveTo(4.0, y);
        double s = (x - 4.0) / n;
        double a = (4.5 + w * 12.0) * (1.0 + (1.0 - f) * 0.5);
        for (int i = 0; i < n; ++i) {
            strand.quadTo(4.0 + s * (i + 0.5), y + ((i % 2 == 0) ? a : -a), 4.0 + s * (i + 1), y);
        }
        g.setBrush(Qt::NoBrush);
        g.setPen(QPen(pal.accent(), 5.5, Qt::SolidLine, Qt::RoundCap));
        g.drawPath(strand);
        QPen hl(QColor(255, 255, 255, 102), 1.8, Qt::CustomDashLine, Qt::RoundCap);
        hl.setDashPattern({2.0, 3.5});
        g.setPen(hl);
        g.drawPath(strand);

        g.setPen(Qt::NoPen);
        g.setBrush(hexColor("8B6A4A"));
        g.drawEllipse(QRectF(0, y - 4.5, 9, 9));

        drawYarnIcon(g, {x, top + H * 0.5}, R - 1.0, pal.accent(), (x / R) * 57.0);
    } else {
        double midY = top + H * 0.5;
        QPainterPath wedge;
        wedge.moveTo(0, midY - 1.5);
        wedge.lineTo(width(), midY - 7.0);
        wedge.lineTo(width(), midY + 7.0);
        wedge.lineTo(0, midY + 1.5);
        wedge.closeSubpath();

        g.setPen(Qt::NoPen);
        g.setBrush(hexColor("E2E0DB"));
        g.drawPath(wedge);

        g.save();
        g.setClipRect(QRectF(0, top, R + f * run, H));
        g.setBrush(pal.accent());
        g.drawPath(wedge);
        g.restore();

        double cx = R + f * run;
        g.setBrush(QColor(0, 0, 0, 45));
        g.drawEllipse(QPointF(cx, midY + 1.5), 20.5, 20.5);
        g.setBrush(Qt::white);
        g.drawEllipse(QPointF(cx, midY), 20.0, 20.0);
        g.save();
        g.translate(cx - 17.0, midY - 17.0);
        drawBit(g, part, 34.0, f, style);
        g.restore();
    }
}

void PlaySlider::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || !isEnabled()) return;
    double R = (look == Look::Yarn) ? 18.0 : 20.0;
    double run = std::max(1.0, width() - 2.0 * R);
    double knobX = R + fracVal() * run;
    double off = e->position().x() - knobX;
    grabOffset = (std::abs(off) <= R) ? off : 0.0;
    dragging = true;
    setFromX(e->position().x());
}

void PlaySlider::mouseMoveEvent(QMouseEvent* e) {
    if (!dragging) return;
    setFromX(e->position().x());
}

void PlaySlider::mouseReleaseEvent(QMouseEvent* e) {
    if (dragging && e->button() == Qt::LeftButton) {
        dragging = false;
        Q_EMIT editingFinished();
    }
}

void PlaySlider::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right) {
        double nf = std::clamp(fracVal() + (e->key() == Qt::Key_Right ? 0.04 : -0.04), 0.0, 1.0);
        setValue(minV + nf * (maxV - minV));
        Q_EMIT valueChanged(val);
        Q_EMIT editingFinished();
        return;
    }
    QWidget::keyPressEvent(e);
}

// ---------------- PlayToggle ----------------

PlayToggle::PlayToggle(const QString& label, bool on, bool plain_, QWidget* parent)
    : QWidget(parent), labelText(label), checked(on), plain(plain_), animPos(on ? 1.0 : 0.0) {
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(32);
    animTimer.setInterval(16);
    connect(&animTimer, &QTimer::timeout, this, [this]() {
        double target = checked ? 1.0 : 0.0;
        animPos += (target - animPos) * 0.28;
        if (std::abs(target - animPos) < 0.01) {
            animPos = target;
            animTimer.stop();
        }
        update();
    });
}

void PlayToggle::setVisuals(Look l, const Style& s) { look = l; style = s; update(); }

void PlayToggle::setChecked(bool on) {
    if (checked == on) return;
    checked = on;
    if (!animTimer.isActive()) animTimer.start();
    update();
}

QSize PlayToggle::sizeHint() const {
    QFont tf = font();
    tf.setPixelSize(13);
    tf.setWeight(QFont::DemiBold);
    int tw = QFontMetrics(tf).horizontalAdvance(labelText);
    return {plain ? (tw + 68) : std::max(220, tw + 72), 32};
}

void PlayToggle::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    if (!isEnabled()) g.setOpacity(0.45);

    QFont tf = font();
    tf.setPixelSize(12);
    tf.setWeight(QFont::DemiBold);
    g.setFont(tf);
    g.setPen(Qt::black);

    int switchX = width() - 54;
    if (plain) {
        int tw = QFontMetrics(tf).horizontalAdvance(labelText);
        g.drawText(QRectF(0, 0, tw + 4, height()), Qt::AlignLeft | Qt::AlignVCenter, labelText);
        switchX = tw + 10;
    } else {
        g.drawText(QRectF(0, 0, switchX - 8, height()), Qt::AlignLeft | Qt::AlignVCenter, labelText);
    }

    auto pal = lookPalette(look);
    double y0 = (height() - 30.0) * 0.5;
    if (look == Look::Yarn) {
        g.setPen(Qt::NoPen);
        g.setBrush(checked ? pal.accent() : hexColor("D9C6B1"));
        g.drawRoundedRect(QRectF(switchX + 3, y0 + 13, 48, 4), 2, 2);
        drawYarnIcon(g, {switchX + 13.5 + animPos * 27.0, y0 + 15.0}, 13.5,
                     checked ? pal.accent() : hexColor("B9A58F"), animPos * 250.0);
    } else {
        g.setPen(Qt::NoPen);
        g.setBrush(checked ? pal.accent() : hexColor("D2CFC8"));
        g.drawRoundedRect(QRectF(switchX + 2, y0 + 2, 50, 26), 13, 13);
        drawCatFace(g, switchX + 14.0 + animPos * 26.0, y0 + 16.0, 30.0 / 44.0, style);
    }
}

void PlayToggle::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton || !isEnabled()) return;
    setChecked(!checked);
    Q_EMIT toggled(checked);
}

// ---------------- Swatches ----------------

static const QStringList SWATCH_HEXES = {
    "050505", "FFFFFF", "8A5A3C", "F08A2C", "F3CB57", "D8382E", "F2A0B5", "8E4FD0", "3E86D0"
};

Swatches::Swatches(const QString& label, const QString& h, QWidget* parent)
    : QWidget(parent), labelText(label), hex(h) {
    setFixedHeight(54);
    setCursor(Qt::PointingHandCursor);
}

void Swatches::setVisuals(Look l, const QString& h) { look = l; hex = h; update(); }

void Swatches::paintEvent(QPaintEvent*) {
    QPainter g(this);
    g.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    QFont tf = font(); tf.setPixelSize(12); tf.setWeight(QFont::DemiBold);
    g.setFont(tf); g.setPen(Qt::black);
    g.drawText(QRectF(0, 0, width(), 18), Qt::AlignLeft | Qt::AlignVCenter, labelText);

    double y = 36.0;
    // Color wheel button at x = 14
    {
        QConicalGradient cg(QPointF(14, y), 0);
        cg.setColorAt(0.0, Qt::red); cg.setColorAt(0.17, Qt::yellow);
        cg.setColorAt(0.33, Qt::green); cg.setColorAt(0.5, Qt::cyan);
        cg.setColorAt(0.67, Qt::blue); cg.setColorAt(0.83, Qt::magenta); cg.setColorAt(1.0, Qt::red);
        g.setPen(Qt::NoPen); g.setBrush(cg);
        g.drawEllipse(QPointF(14, y), 13.0, 13.0);
        g.setBrush(hexColor(hex));
        g.setPen(QPen(Qt::white, 1.5));
        g.drawEllipse(QPointF(14, y), 8.0, 8.0);
    }

    for (int i = 0; i < SWATCH_HEXES.size(); ++i) {
        double cx = 44.0 + i * 28.0;
        const QString& h = SWATCH_HEXES[i];
        bool on = (h.compare(hex, Qt::CaseInsensitive) == 0);
        if (look == Look::Yarn) {
            drawYarnIcon(g, {cx, y}, 11.5, hexColor(h), 0);
        } else {
            g.setBrush(hexColor(h));
            g.setPen(QPen(QColor(0, 0, 0, 46), 1.0));
            g.drawEllipse(QPointF(cx, y), 11.0, 11.0);
        }
        if (on) {
            g.setBrush(Qt::NoBrush);
            g.setPen(QPen(Qt::black, 2.0));
            g.drawEllipse(QPointF(cx, y), 13.5, 13.5);
        }
    }
}

void Swatches::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    double x = e->position().x(), y = e->position().y();
    if (y < 18.0) return;
    if (std::hypot(x - 14.0, y - 36.0) <= 15.0) {
        QColor chosen = QColorDialog::getColor(hexColor(hex), this, L("edit.anyColour"));
        if (chosen.isValid()) {
            hex = toHex(chosen);
            update();
            Q_EMIT colorPicked(hex);
        }
        return;
    }
    for (int i = 0; i < SWATCH_HEXES.size(); ++i) {
        double cx = 44.0 + i * 28.0;
        if (std::hypot(x - cx, y - 36.0) <= 13.5) {
            hex = SWATCH_HEXES[i];
            update();
            Q_EMIT colorPicked(hex);
            return;
        }
    }
}

// ---------------- TilesGrid ----------------

TilesGrid::TilesGrid(const QString& label, int columns, QWidget* parent)
    : QWidget(parent), labelText(label), cols(columns) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(5);
    auto* lbl = new QLabel(labelText, this);
    lbl->setStyleSheet("font-size: 12px; font-weight: 600; color: black;");
    v->addWidget(lbl);
    auto* grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(6);
    v->addLayout(grid);
}

void TilesGrid::setItems(Look look, const QVector<TileItem>& items) {
    auto* v = qobject_cast<QVBoxLayout*>(layout());
    auto* grid = qobject_cast<QGridLayout*>(v->itemAt(1)->layout());
    while (auto* it = grid->takeAt(0)) {
        if (auto* w = it->widget()) w->deleteLater();
        delete it;
    }
    auto pal = lookPalette(look);
    for (int i = 0; i < items.size(); ++i) {
        const auto& item = items[i];
        auto* btn = new QPushButton(this);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFlat(true);
        btn->setMinimumHeight(cols <= 3 ? 82 : 76);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        QColor bg = item.active ? pal.accent() : pal.tile();
        QColor fg = item.active ? pal.ink : QColor(Qt::black);
        btn->setStyleSheet(QString(
            "QPushButton { background: %1; color: %2; border: none; border-radius: 10px; padding: 4px; }"
            "QPushButton:hover { background: %3; }")
            .arg(bg.name(), fg.name(), bg.darker(105).name()));
        auto* bl = new QVBoxLayout(btn);
        bl->setContentsMargins(3, 5, 3, 5);
        bl->setSpacing(2);
        auto* iconLbl = new QLabel(btn);
        iconLbl->setAlignment(Qt::AlignCenter);
        iconLbl->setFixedHeight(cols <= 3 ? 48 : 44);
        iconLbl->setPixmap(item.pixmap);
        iconLbl->setStyleSheet("background: transparent;");
        iconLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        bl->addWidget(iconLbl);

        auto* txtLbl = new QLabel(item.label, btn);
        txtLbl->setAlignment(Qt::AlignCenter);
        txtLbl->setWordWrap(true);
        txtLbl->setAttribute(Qt::WA_TransparentForMouseEvents);
        txtLbl->setStyleSheet(QString("font-size: 10px; font-weight: %1; color: %2; background: transparent;")
                                  .arg(item.active ? "700" : "500", fg.name()));
        bl->addWidget(txtLbl);

        auto fn = item.onPick;
        connect(btn, &QPushButton::clicked, this, [fn]() { if (fn) fn(); });
        grid->addWidget(btn, i / cols, i % cols);
    }
}

// ---------------- LanguageDialog ----------------

LanguageDialog::LanguageDialog(Model* model_, QWidget* parent)
    : QDialog(parent), model(model_) {
    setWindowTitle(L("language.title"));
    setFixedWidth(360);
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(16, 16, 16, 16);
    lay->setSpacing(10);
    rebuild();
}

void LanguageDialog::rebuild() {
    auto pal = lookPalette(model->look);
    setObjectName("langDialog");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(QString("#langDialog { background: #%1; color: black; } QLabel { color: black; background: transparent; }").arg(pal.cardHex));
    auto* lay = qobject_cast<QVBoxLayout*>(layout());
    while (auto* it = lay->takeAt(0)) {
        if (auto* w = it->widget()) w->deleteLater();
        delete it;
    }

    auto* title = new QLabel(L("language.title"), this);
    title->setStyleSheet("font-size: 15px; font-weight: 700; color: black;");
    lay->addWidget(title);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("background: transparent;");
    auto* container = new QWidget(scroll);
    auto* grid = new QGridLayout(container);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(10);

    auto say = [](const Language* l) {
        if (l && l->texts.contains("word.meow")) return l->texts.value("word.meow");
        if (Lang::english() && Lang::english()->texts.contains("word.meow")) return Lang::english()->texts.value("word.meow");
        return QString("MEOW!");
    };

    int idx = 0;
    auto addCard = [&](const QString& id, const QString& word, const QString& name) {
        bool on = (model->language == id);
        auto* btn = new QPushButton(container);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setFlat(true);
        btn->setStyleSheet("QPushButton { background: transparent; border: none; text-align: left; }");
        auto* vl = new QVBoxLayout(btn);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(4);
        auto* bub = new QLabel(word, btn);
        bub->setAlignment(Qt::AlignCenter);
        bub->setFixedHeight(40);
        bub->setAttribute(Qt::WA_TransparentForMouseEvents);
        bub->setStyleSheet(QString("background: %1; color: %2; border: 1px solid rgba(0,0,0,36);"
                                   " border-radius: 13px; font-size: 15px; font-weight: 900; padding: 0 8px;")
                               .arg(on ? pal.accent().name() : "#FFFFFF", on ? pal.ink.name() : "#000000"));
        vl->addWidget(bub);
        auto* nl = new QLabel(name, btn);
        nl->setAttribute(Qt::WA_TransparentForMouseEvents);
        nl->setStyleSheet(QString("font-size: 12px; font-weight: %1; color: black; padding-left: 4px;")
                              .arg(on ? "700" : "500"));
        vl->addWidget(nl);
        connect(btn, &QPushButton::clicked, this, [this, id]() {
            model->setLanguage(id);
            accept();
        });
        grid->addWidget(btn, idx / 2, idx % 2);
        idx++;
    };

    const Language* autoMatch = Lang::match(Lang::systemLanguages());
    addCard("", say(autoMatch ? autoMatch : Lang::english()), L("language.auto"));
    for (const auto& l : Lang::all()) {
        QString label = (!l.file.isEmpty() && !l.author.isEmpty()) ? QString("%1 (%2)").arg(l.name, l.author) : l.name;
        addCard(l.id, say(&l), label);
    }

    scroll->setWidget(container);
    scroll->setFixedHeight(std::min(300, ((idx + 1) / 2) * 76 + 10));
    lay->addWidget(scroll);

    auto addActionBtn = [&](const QString& text, std::function<void()> fn) {
        auto* b = new QPushButton(text, this);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(32);
        b->setStyleSheet("QPushButton { background: rgba(0,0,0,16); color: black; border: none;"
                         " border-radius: 9px; text-align: left; padding: 0 10px; font-size: 12px; font-weight: 600; }"
                         "QPushButton:hover { background: rgba(0,0,0,28); }");
        connect(b, &QPushButton::clicked, this, [fn]() { fn(); });
        lay->addWidget(b);
    };

    addActionBtn("+  " + L("language.add"), [this]() {
        QString path = QFileDialog::getOpenFileName(this, L("language.pick"), QString(), "JSON (*.json)");
        if (path.isEmpty()) return;
        Language::Problem prob = Language::Problem::None;
        auto added = Lang::add(path, &prob);
        if (added) {
            model->setLanguage(added->id);
            int total = 0, done = 0;
            if (const auto* en = Lang::english()) {
                for (auto it = en->texts.begin(); it != en->texts.end(); ++it) {
                    if (Language::baseKey(it.key()) == it.key()) {
                        total++;
                        if (added->texts.contains(it.key())) done++;
                    }
                }
            }
            QMessageBox::information(this, "Cat Cursor",
                L("language.added", {{"name", added->name}, {"done", QString::number(done)}, {"total", QString::number(total)}}));
            accept();
        } else {
            QString reason = (prob == Language::Problem::Json) ? L("language.badJson") : L("language.badEmpty");
            QMessageBox::warning(this, "Cat Cursor", L("language.bad", {{"reason", reason}}));
        }
    });

    addActionBtn("✎  " + L("language.create"), [this]() {
        QString path = QFileDialog::getSaveFileName(this, L("language.create"), "my-language.json", "JSON (*.json)");
        if (path.isEmpty()) return;
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(Lang::templateJson().toUtf8());
            f.close();
            QMessageBox::information(this, "Cat Cursor", L("language.created"));
        }
    });

    if (Lang::now() && !Lang::now()->file.isEmpty()) {
        addActionBtn("✕  " + L("language.remove"), [this]() {
            if (Lang::now()) Lang::remove(*Lang::now());
            model->setLanguage("");
            accept();
        });
    }
}

} // namespace cat
