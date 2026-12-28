#include "Effects.hpp"
#include "Lang.hpp"
#include "Still.hpp"
#include "Toys.hpp"

#include <QFont>
#include <QFontMetricsF>
#include <QPainterPath>

namespace cat {

bool Effects::active(const Animator& a) {
    if (a.toyShow > 0.02f) return true;
    switch (a.act) {
    case Act::LeftPaw:
    case Act::RightPaw:
    case Act::BothPaws:
    case Act::Sleep:
    case Act::Meow:
    case Act::Purr:
    case Act::Fall:
        return true;
    default:
        return false;
    }
}

static QFont bubbleFont(qreal size, const QString& text) {
    bool cjk = false;
    for (QChar ch : text) {
        if (ch.unicode() >= 0x2E80 && ch.unicode() < 0xFF00) { cjk = true; break; }
    }
    QFont f;
    if (!cjk) {
        f.setFamily("Comic Neue");
        f.setStyleHint(QFont::SansSerif);
    }
    f.setPixelSize(std::max(8, int(std::lround(size))));
    f.setWeight(QFont::Black);
    return f;
}

static void drawLine(QPainter& c, const QVector<QPointF>& pts, const QColor& col, qreal w, const QColor& halo) {
    if (pts.size() < 2) return;
    QPainterPath p;
    p.moveTo(pts[0]);
    for (int i = 1; i < pts.size(); ++i) p.lineTo(pts[i]);
    c.setBrush(Qt::NoBrush);
    if (halo.isValid() && halo.alpha() > 0) {
        c.setPen(QPen(halo, w + 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        c.drawPath(p);
    }
    c.setPen(QPen(col, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    c.drawPath(p);
}

static void drawOvalBubble(QPainter& c, const QRectF& r, qreal w) {
    c.setBrush(Qt::white);
    c.setPen(QPen(QColor(10, 10, 10), w));
    c.drawEllipse(r);
    if (r.width() > 30.0) {
        c.setBrush(Qt::NoBrush);
        c.setPen(QPen(QColor(10, 10, 10), w * 0.55));
        c.drawEllipse(r.adjusted(-0.6 + 1.1, 1.0 - 0.8, 0.6 + 1.1, -1.0 - 0.8));
    }
}

static void drawTextYUp(QPainter& c, const QString& s, QPointF at, qreal size,
                        const QColor& color, const QColor& halo, qreal tiltRad) {
    c.save();
    c.translate(at);
    c.rotate(tiltRad * 180.0 / PI);
    c.scale(1.0, -1.0); // unflip text so it is right-side-up in Y-up canvas
    QFont font = bubbleFont(size, s);
    c.setFont(font);
    QFontMetricsF fm(font);
    QRectF br = fm.tightBoundingRect(s);
    QPointF origin(-br.width() / 2.0 - br.left(), (fm.ascent() - fm.descent()) / 2.0 - 1.0);
    if (halo.isValid() && halo.alpha() > 0) {
        QPainterPath tp;
        tp.addText(origin, font, s);
        QColor hc = halo;
        hc.setAlphaF(color.alphaF() * 0.9);
        c.setBrush(Qt::NoBrush);
        c.setPen(QPen(hc, size * 0.22, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        c.drawPath(tp);
    }
    c.setPen(color);
    c.setBrush(Qt::NoBrush);
    c.drawText(origin, s);
    c.restore();
}

static void drawShape(QPainter& c, const QPainterPath& p, const QColor& col, const QColor& halo) {
    c.setBrush(Qt::NoBrush);
    c.setPen(QPen(halo, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    c.drawPath(p);
    c.setPen(Qt::NoPen);
    c.setBrush(col);
    c.drawPath(p);
}

static void drawHeart(QPainter& c, QPointF o, qreal r, const QColor& col, const QColor& halo) {
    auto q = [&](qreal x, qreal y) { return QPointF(o.x() + x * r, o.y() + y * r); };
    QPainterPath p;
    p.moveTo(q(0, -0.9));
    p.cubicTo(q(-1.5, 0.1), q(-0.8, 1.25), q(0, 0.5));
    p.cubicTo(q(0.8, 1.25), q(1.5, 0.1), q(0, -0.9));
    p.closeSubpath();
    drawShape(c, p, col, halo);
}

static void drawStar(QPainter& c, QPointF o, qreal r, const QColor& col, const QColor& halo) {
    QPainterPath p;
    for (int i = 0; i < 10; ++i) {
        qreal g = qreal(i) / 10.0 * TWO_PI + PI * 0.5;
        qreal k = (i % 2 == 0) ? r : r * 0.48;
        QPointF q(o.x() + std::cos(g) * k, o.y() + std::sin(g) * k);
        if (i == 0) p.moveTo(q); else p.lineTo(q);
    }
    p.closeSubpath();
    drawShape(c, p, col, halo);
}

void Effects::draw(QPainter& c, const Animator& a, const RigFrame& f, const Style& s, bool bones) {
    qreal t = a.t;
    QPointF head(f.head.x, f.head.y);
    qreal top = f.earTop.y;
    QColor accent = hexColor(s.accent);
    QColor white = hexColor("FAFAF7");

    if (a.toyShow > 0.02f) drawPlaythingOnCanvas(c, a);

    switch (a.act) {
    case Act::LeftPaw:
    case Act::RightPaw:
    case Act::BothPaws: {
        qreal k = (t - 0.09) / 0.3;
        if (k > 0.0 && k < 1.0) {
            QPointF p(f.paw.x, f.paw.y);
            qreal dir = a.heading;
            qreal base = std::atan2(std::sin(dir) * 0.42, std::cos(dir));
            QColor ink(26, 26, 26, int(std::lround((1.0 - k) * 255)));
            QColor wh = white; wh.setAlphaF(0.8 * (1.0 - k));
            for (int i = -2; i <= 2; ++i) {
                qreal g = base + i * 0.5, r0 = 9.0 + 7.0 * k, r1 = r0 + 7.0 * (1.0 - k * 0.6);
                QPointF u(std::cos(g), std::sin(g) * 0.75);
                drawLine(c, {p + u * r0, p + u * r1}, ink, 1.7, wh);
            }
        }
        break;
    }
    case Act::Sleep:
        if (t > 1.2) {
            for (int i = 0; i < 3; ++i) {
                qreal k = std::fmod((t - 1.2) / 2.7 + qreal(i) / 3.0, 1.0);
                qreal al = std::min(1.0, k * 6.0) * (1.0 - k);
                QColor col(38, 38, 38, int(std::lround(al * 255)));
                drawTextYUp(c, "Z", {head.x() + 12.0 + 17.0 * k + std::sin(k * 7.0) * 2.0, top + 2.0 + 36.0 * k},
                            9.0 + 9.0 * k, col, white, 0.15);
            }
        }
        break;
    case Act::Meow: {
        qreal pop = std::min(1.0, t / 0.13), out = std::max(0.0, (t - 0.88) / 0.22);
        qreal k = (pop < 1.0 ? pop * 1.12 : 1.0) * (1.0 - out * 0.35);
        qreal size = (0.62 + 0.5 * a.loudness) * k, alpha = 1.0 - out;
        if (size > 0.05) {
            c.save();
            c.setOpacity(c.opacity() * alpha);
            qreal left = std::cos(double(a.heading)) > 0.2 ? 1.0 : -1.0;
            QString says = s.says();
            QFontMetricsF fm(bubbleFont(23.0, says));
            qreal w = std::max(60.0, fm.horizontalAdvance(says) + 28.0);
            qreal half = w / 2.0 * size;
            qreal cx = std::clamp(head.x() + left * 26.0, half + 4.0, double(CANVAS_W) - half - 4.0);
            qreal cy = std::min(top + 24.0, double(CANVAS_H) - 21.0);
            c.translate(cx, cy);
            c.scale(size, size);
            drawOvalBubble(c, QRectF(-left * 14.0 - 4.2, -24.0 - 4.2 * 0.85, 8.4, 8.4 * 0.85), 2.0);
            drawOvalBubble(c, QRectF(-left * 18.0 - 2.6, -32.0 - 2.6 * 0.85, 5.2, 5.2 * 0.85), 2.0);
            qreal wob = std::sin(t * 18.0) * 0.02;
            c.rotate((wob + 0.02) * 180.0 / PI);
            drawOvalBubble(c, QRectF(-w / 2.0, -17.0, w, 34.0), 3.0);
            drawTextYUp(c, says, {0, 0}, 23.0, QColor(10, 10, 10), QColor(), 0.03);
            c.restore();
        }
        break;
    }
    case Act::Purr: {
        for (int i = 0; i < 4; ++i) {
            qreal k = t / 1.5 - i * 0.16;
            if (k <= 0.0 || k >= 1.0) continue;
            qreal side = (i % 2 == 0) ? 1.0 : -1.0;
            QColor col = accent; col.setAlphaF(1.0 - k * k);
            QColor wh = white; wh.setAlphaF(1.0 - k * k);
            drawHeart(c, {head.x() + side * (17.0 + i * 4.0) + std::sin(k * 8.0) * 2.0, top - 8.0 + 34.0 * k},
                      5.5 + (i % 3) * 1.6, col, wh);
        }
        qreal v = std::sin(t * 45.0);
        for (qreal side : {-1.0, 1.0}) {
            const qreal radii[2] = {46.0, 51.0};
            for (int i = 0; i < 2; ++i) {
                qreal x = 120.0 + side * (radii[i] + v);
                QPainterPath q; q.moveTo(x, 82); q.quadTo(x + side * 5.0, 93, x, 104);
                c.setBrush(Qt::NoBrush);
                c.setPen(QPen(QColor(115, 115, 115, i == 0 ? 191 : 89), 1.6, Qt::SolidLine, Qt::RoundCap));
                c.drawPath(q);
            }
        }
        break;
    }
    case Act::Fall:
        if (t > 0.8) {
            qreal fade = std::min(1.0, (t - 0.8) * 5.0) * std::min(1.0, std::max(0.0, (2.6 - t) * 4.0));
            QColor col = accent; col.setAlphaF(fade);
            QColor wh = white; wh.setAlphaF(fade);
            for (int i = 0; i < 5; ++i) {
                qreal g = qreal(i) / 5.0 * TWO_PI + t * 4.0;
                drawStar(c, {head.x() + std::cos(g) * 23.0, head.y() + 27.0 + std::sin(g) * 7.0},
                         4.2 - std::sin(g), col, wh);
            }
        }
        break;
    default: break;
    }

    if (bones) {
        static const char* cols[] = {"E8536B", "4FB3E0", "E8536B", "4FB3E0", "9A6BE8", "E5B437", "62D08C", "62D08C"};
        for (int i = 0; i < f.bones.size(); ++i) {
            QColor col = hexColor(cols[i % 8]);
            QVector<QPointF> pts;
            pts.reserve(f.bones[i].size());
            for (const auto& v : f.bones[i]) pts.push_back({v.x, v.y});
            drawLine(c, pts, col, 1.3, QColor());
            for (const auto& pt : pts) {
                c.setBrush(Qt::white);
                c.setPen(QPen(col, 0.7));
                c.drawEllipse(QRectF(pt.x() - 1.5, pt.y() - 1.5, 3.0, 3.0));
            }
        }
    }
}

void Effects::drawSticker(QPainter& c, const Animator& a, const Style& s) {
    QImage img = Sticker::image(s);
    if (img.isNull()) return;
    qreal t = a.t, T = a.time, w = a.phase * TWO_PI;
    qreal left = std::cos(double(a.heading)) <= 0.0 ? 1.0 : -1.0;
    qreal x = 0, y = 0, rot = 0, sx = 1, sy = 1;
    switch (a.act) {
    case Act::Walk:
    case Act::Drag: y = std::abs(std::sin(w)) * 9; rot = std::sin(w) * 0.12; sy = 1 + std::sin(w * 2) * 0.05; sx = 2 - sy; break;
    case Act::Run: y = std::abs(std::sin(w)) * 16; rot = left * 0.2 + std::sin(w) * 0.08; sy = 1 + std::abs(std::sin(w)) * 0.1; sx = 2 - sy; break;
    case Act::LeftPaw:
    case Act::RightPaw:
    case Act::BothPaws: {
        qreal k = t < 0.07 ? t / 0.07 : std::max(0.0, 1.0 - (t - 0.07) / 0.3);
        sy = 1 - 0.25 * k; sx = 1 + 0.2 * k; rot = left * 0.18 * k; break;
    }
    case Act::Fall: rot = t < 0.8 ? t / 0.8 * 4 * PI : PI * 0.5 * left * std::min(1.0, std::max(0.0, (2.6 - t) * 3)); y = t < 0.8 ? 8 : 0; break;
    case Act::Purr: rot = std::sin(T * 12) * 0.12; x = std::sin(T * 40) * 0.8; break;
    case Act::Roll: rot = double(a.rollAngle) * left; break;
    case Act::Sleep: { qreal k = std::min(1.0, t * 2); sy = 1 - 0.28 * k + std::sin(T * 1.6) * 0.03; sx = 1 + 0.14 * k; break; }
    case Act::Meow: sy = 1 + std::sin(std::min(1.0, t) * PI) * 0.14; sx = 2 - sy; break;
    case Act::Stretch:
    case Act::Wake: sx = 1 + std::sin(std::min(1.0, t) * PI) * 0.22; sy = 2 - sx; break;
    case Act::Loading: rot = std::sin(T * 3) * 0.15; break;
    case Act::Play: rot = left * 0.08 + std::sin(T * 8) * 0.1; y = std::abs(std::sin(T * 4)) * 7; sy = 1 + std::sin(T * 8) * 0.05; sx = 2 - sy; break;
    default: sy = 1 + std::sin(T * 2.4) * 0.025; sx = 2 - sy; break;
    }

    constexpr qreal D = 78.0;
    c.save();
    c.setPen(Qt::NoPen);
    c.setBrush(QColor(0, 0, 0, 33));
    c.drawEllipse(QRectF(122 - 28 * sx, 50, 60 * sx, 16));

    bool spin = (a.act == Act::Roll || a.act == Act::Fall);
    qreal anchorY = spin ? 0.5 : (s.imageFile.isEmpty() ? 0.2 : 0.08);
    c.translate(120 + x, 58 + y + (spin ? D * 0.42 : 0));
    c.rotate(rot * 180.0 / PI);
    c.scale(sx, -sy); // unflip QImage in Y-up canvas
    QRectF target(-D * 0.5, -(1.0 - anchorY) * D, D, D);
    c.drawImage(target, img);
    c.restore();
}

void Effects::drawYarnBall(QPainter& c, float spin) {
    constexpr qreal r = 16.0;
    QColor gold = hexColor(lookPalette(g_lookNow).accentHex);
    QColor dark = hexColor(g_lookNow == Look::Yarn ? "8E2239" : "B98A1E");

    c.setPen(Qt::NoPen);
    c.setBrush(QColor(0, 0, 0, 36));
    c.drawEllipse(QRectF(20, 11, 34, 11));

    QPainterPath tail;
    tail.moveTo(38, 18);
    tail.cubicTo(48, 8, 52, 22, 61, 15);
    c.setBrush(Qt::NoBrush);
    c.setPen(QPen(Qt::white, 4.6, Qt::SolidLine, Qt::RoundCap));
    c.drawPath(tail);

    c.setPen(Qt::NoPen);
    c.setBrush(Qt::white);
    c.drawEllipse(QRectF(32 - r - 1.8, 32 - r - 1.8, 2 * r + 3.6, 2 * r + 3.6));

    c.setBrush(Qt::NoBrush);
    c.setPen(QPen(gold, 2.0, Qt::SolidLine, Qt::RoundCap));
    c.drawPath(tail);

    c.save();
    c.translate(32, 32);
    c.rotate(double(spin) * 180.0 / PI);
    QPainterPath clip;
    clip.addEllipse(QRectF(-r, -r, 2 * r, 2 * r));
    c.setClipPath(clip);
    c.setPen(Qt::NoPen);
    c.setBrush(gold);
    c.drawRect(QRectF(-r, -r, 2 * r, 2 * r));

    c.setBrush(Qt::NoBrush);
    c.setPen(QPen(dark, 1.1, Qt::SolidLine, Qt::RoundCap));
    const std::pair<qreal, int> groups[3] = {{0.5, 5}, {-1.0, 4}, {2.2, 4}};
    for (auto [g, n] : groups) {
        c.save();
        c.rotate(g * 180.0 / PI);
        for (int i = 0; i < n; ++i) {
            qreal y = 3.0 + i * 3.2;
            QPainterPath q;
            q.moveTo(-r, y - 5.0);
            q.quadTo(0.0, y + 7.0, r * 0.7, y - 3.0);
            c.drawPath(q);
        }
        c.restore();
    }
    c.restore();
}

} // namespace cat
