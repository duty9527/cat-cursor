#include "Toys.hpp"
#include "Lang.hpp"
#include "Pose.hpp"
#include "Rig.hpp"
#include "Style.hpp"

#include <QPainterPath>

namespace cat {

QString playthingId(Plaything t) {
    static const char* k[] = {"none", "any", "yarn", "mouse", "feather", "fish"};
    return k[std::clamp(int(t), 0, PLAYTHING_COUNT - 1)];
}
Plaything playthingFromId(const QString& s) {
    for (int i = 0; i < PLAYTHING_COUNT; ++i)
        if (playthingId(Plaything(i)) == s) return Plaything(i);
    return Plaything::Yarn;
}
QString playthingLabel(Plaything t) { return L("toy." + playthingId(t)); }
bool playthingIsReal(Plaything t) {
    return t == Plaything::Yarn || t == Plaything::Mouse || t == Plaything::Feather || t == Plaything::Fish;
}
Plaything playthingPick(Plaything t) {
    if (t == Plaything::Any) return REAL_PLAYTHINGS[randInt(0, 3)];
    if (t == Plaything::None) return Plaything::Yarn;
    return t;
}

static void bat(float t, float& side, float& along, bool& high) {
    float c = t / 0.75f;
    int n = int(c);
    side = (n % 2 == 0) ? 1.f : -1.f;
    along = frac(c);
    high = (n % 5 == 4);
}

ToySpot playthingSpot(Plaything toy, float t) {
    ToySpot s;
    switch (toy) {
    case Plaything::Mouse: {
        float u = std::fmod(t, 5.6f);
        float g = TWO_PI * smooth(u / 2.8f);
        s.p = {48.f + 7.f * std::sin(2.f * g), 22.f * std::sin(g), 5.f};
        s.back = (u < 2.8f && std::cos(g) < 0.f);
        if (u > 3.1f && u < 4.6f) {
            s.p.y = std::sin(t * 42.f) * 0.7f;
            s.turn = std::sin(t * 31.f) * 0.05f;
        }
        break;
    }
    case Plaything::Feather:
        s.p = {37.f + 3.f * std::sin(t * 2.3f), 15.f * std::sin(t * 1.9f), 47.f + 9.f * std::sin(t * 3.1f)};
        s.turn = 0.45f * std::sin(t * 1.9f + 1.2f) + 0.12f * std::sin(t * 9.f);
        break;
    case Plaything::Fish: {
        float u = std::fmod(t, 6.4f);
        V3 floorP{42.f, 0.f, 6.f}, heldP{-1.f, 0.f, 53.f};
        if (u < 2.1f) {
            float q = frac(u / 0.7f), hop = 4.f * q * (1.f - q);
            s.p = floorP + V3{0.f, 0.f, 13.f * hop};
            s.turn = std::sin(q * TWO_PI) * 0.5f;
        } else if (u < 5.4f) {
            float k = smooth((u - 2.1f) / 0.4f);
            s.p = floorP + (heldP - floorP) * k + V3{0.f, std::sin(t * 15.f) * 0.8f * k, std::sin(t * 15.f) * 1.2f * k + 10.f * std::sin(k * PI)};
            s.turn = k * (0.25f + std::sin(t * 15.f) * 0.09f);
        } else {
            float k = smooth((u - 5.4f) / 0.5f);
            s.p = heldP + (floorP - heldP) * k + V3{0.f, 0.f, 10.f * std::sin(k * PI)};
            s.turn = (1.f - k) * 0.25f;
        }
        break;
    }
    default: {
        float a = 1.f, q = 0.f; bool high = false;
        bat(t, a, q, high);
        float e = 1.f - (1.f - q) * (1.f - q);
        s.p = {42.f, a * 12.f * (1.f - 2.f * e), 8.5f + (high ? 34.f : 4.f) * 4.f * q * (1.f - q)};
        s.turn = -s.p.y / 8.5f;
        break;
    }
    }
    return s;
}

static void crouch(Pose& p) {
    p.hip = {-11.f, 0.f, 18.f}; p.chest = {6.f, 0.f, 30.f}; p.head = {17.f, 0.f, 50.f};
    p.hipR = 18.f; p.chestR = 14.f; p.headPitch = -0.22f;
    p.fl = {19.f, 7.f, 5.f}; p.fr = {19.f, -7.f, 5.f};
    p.hl = {-1.f, 11.f, 5.f}; p.hr = {-1.f, -11.f, 5.f};
}

void playthingPose(Plaything toy, Pose& p, float t) {
    ToySpot sp = playthingSpot(toy, t);
    float y = sp.p.y, z = sp.p.z;
    p.tailBase = {-13.f, 0.f, -4.f}; p.tailUp = 0.35f; p.tailCurl = 0.1f;
    p.tailSide = std::sin(t * 5.f) * 0.6f; p.tailSideCurl = std::sin(t * 5.f - 0.9f) * 0.12f;

    switch (toy) {
    case Plaything::Mouse: {
        float u = std::fmod(t, 5.6f);
        p.tailBase = {-11.f, 0.f, 5.f}; p.tailUp = 1.f;
        if (u < 2.8f) {
            float w = u > 1.7f ? 1.f : 0.3f;
            p.hip = {-15.f, std::sin(t * 17.f) * 2.6f * w, 33.f}; p.chest = {9.f, 0.f, 20.f};
            p.head = {20.f, y * 0.22f, 35.f}; p.headPitch = -0.12f; p.headYaw = y * 0.034f;
            p.fl = {25.f, 6.f, 5.f}; p.fr = {25.f, -6.f, 5.f};
            p.tailSide = std::sin(t * 9.f) * 0.5f;
        } else if (u < 3.1f) {
            p.lift = 15.f * std::sin((u - 2.8f) / 0.3f * PI); p.squash = 0.07f;
            p.hip = {-10.f, 0.f, 35.f}; p.chest = {15.f, 0.f, 33.f}; p.head = {28.f, 0.f, 49.f};
            p.headPitch = -0.25f; p.fl = {36.f, 6.f, 20.f}; p.fr = {36.f, -6.f, 20.f};
        } else if (u < 4.6f) {
            float b = std::sin(t * 12.f) * 1.3f;
            p.hip = {-13.f, 0.f, 36.f}; p.chest = {15.f, 0.f, 21.f};
            p.head = {25.f, 0.f, 38.f + b}; p.headPitch = -0.3f + b * 0.04f; p.headRoll = std::sin(t * 6.f) * 0.12f;
            p.fl = {42.f, 6.f, 7.f}; p.fr = {42.f, -6.f, 7.f};
            p.squash = u < 3.25f ? -0.1f : 0.f; p.tailSide = std::sin(t * 11.f) * 0.5f;
        } else {
            p.hip = {-14.f, 0.f, 28.f}; p.chest = {6.f, 0.f, 29.f}; p.head = {17.f, 0.f, 51.f};
            p.headRoll = 0.2f; p.headPitch = -0.1f; p.fl = {24.f, 7.f, 5.f}; p.fr = {20.f, -7.f, 5.f};
        }
        break;
    }
    case Plaything::Feather: {
        float c = t / 0.7f, q = frac(c);
        bool jump = (int(c) % 4 == 3), left = (y > 0.f);
        p.hip = {-9.f, 0.f, 18.f}; p.chest = {3.f, 0.f, 38.f}; p.head = {9.f, y * 0.18f, 63.f};
        p.hipR = 18.f; p.chestR = 14.f;
        p.fl = {13.f, 6.f, 5.f}; p.fr = {13.f, -6.f, 5.f}; p.hl = {3.f, 11.f, 5.f}; p.hr = {3.f, -11.f, 5.f};
        p.headYaw = y * 0.03f; p.headPitch = 0.1f + (z - 47.f) * 0.02f; p.headRoll = y * 0.01f;
        if (jump && q < 0.6f) {
            float k = std::sin(q / 0.6f * PI);
            p.lift = 9.f * k; p.hip.z += 8.f * k; p.squash = 0.06f * k;
            p.fl = {31.f, y + 5.f, z - 8.f}; p.fr = {31.f, y - 5.f, z - 8.f};
        } else if (q < 0.45f) {
            V3 to{30.f, y, z - 6.f + 6.f * std::cos(q / 0.45f * PI)};
            if (left) p.fl = to; else p.fr = to;
        } else {
            V3 up{23.f, left ? 8.f : -8.f, 27.f};
            if (left) p.fl = up; else p.fr = up;
        }
        break;
    }
    case Plaything::Fish: {
        float u = std::fmod(t, 6.4f);
        if (u < 2.1f) {
            float q = frac(u / 0.7f);
            bool left = (int(u / 0.7f) % 2 == 0);
            crouch(p);
            p.head.z += (z - 6.f) * 0.35f; p.headPitch = -0.3f + (z - 6.f) * 0.025f;
            V3 paw = q < 0.25f ? V3{38.f, left ? 3.f : -3.f, 9.f}
                               : V3{28.f, left ? 7.f : -7.f, 5.f + 14.f * smooth((q - 0.6f) / 0.3f)};
            if (left) p.fl = paw; else p.fr = paw;
        } else if (u < 5.4f) {
            float k = std::sin(t * 15.f) * 6.f;
            p.rollX = PI * 0.92f; p.lift = 2.f;
            p.hip = {-16.f, 0.f, 33.f}; p.chest = {12.f, 0.f, 34.f}; p.head = {31.f, 0.f, 33.f};
            p.headPitch = -0.6f; p.headYaw = 0.3f;
            p.fl = {13.f, 9.f, -4.f}; p.fr = {13.f, -9.f, -4.f};
            p.hl = {-15.f + k, 7.f, -2.f}; p.hr = {-15.f - k, -7.f, -2.f};
            p.tailUp = 0.f; p.tailCurl = 0.03f; p.tailBase = {-13.f, 0.f, 0.f};
        } else {
            crouch(p);
        }
        break;
    }
    default: {
        float a = 1.f, q = 0.f; bool high = false;
        bat(t, a, q, high);
        crouch(p);
        p.head.y = y * 0.3f; p.headYaw = y * 0.035f; p.headRoll = -y * 0.008f;
        if (high) { p.head.z += (z - 8.f) * 0.3f; p.headPitch += (z - 8.f) * 0.022f; }
        V3 hit{36.f, a * (12.f - 10.f * std::min(1.f, q / 0.25f)), 11.f};
        V3 wait{30.f, -a * 13.f, 7.f + 11.f * smooth((q - 0.45f) / 0.3f)};
        if (q < 0.35f) { if (a > 0.f) p.fl = hit; else p.fr = hit; }
        if (q > 0.45f) { if (a > 0.f) p.fr = wait; else p.fl = wait; }
        break;
    }
    }
}

bool playthingHappy(Plaything toy, float t) {
    if (toy == Plaything::Mouse) { float u = std::fmod(t, 5.6f); return u > 3.2f && u < 4.6f; }
    if (toy == Plaything::Fish) { float u = std::fmod(t, 6.4f); return u > 2.6f && u < 5.3f; }
    return false;
}

void paintPlaything(Plaything toy, QPainter& c, float t) {
    auto oval = [](qreal x, qreal y, qreal rx, qreal ry) {
        QPainterPath p; p.addEllipse(QRectF(x - rx, y - ry, 2 * rx, 2 * ry)); return p;
    };
    auto edge = [&](const QVector<QPainterPath>& list) {
        QPen pen(hexColor("FAFAF7"), 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        c.setBrush(Qt::NoBrush);
        c.setPen(pen);
        for (const auto& path : list) c.drawPath(path);
    };
    auto fill = [&](const QPainterPath& path, const QString& hex) {
        c.setPen(Qt::NoPen);
        c.setBrush(hexColor(hex));
        c.drawPath(path);
        c.setBrush(Qt::NoBrush);
        c.setPen(QPen(QColor(0, 0, 0, 56), 0.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        c.drawPath(path);
    };
    auto line = [&](const QPainterPath& path, const QString& hex, qreal w, float al = 1.f) {
        c.setBrush(Qt::NoBrush);
        c.setPen(QPen(hexColor(hex, al), w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        c.drawPath(path);
    };

    switch (toy) {
    case Plaything::Mouse: {
        qreal wag = std::sin(t * 14.f) * 3.0;
        QPainterPath tail; tail.moveTo(-10, -2); tail.cubicTo(-15, -5, -18, 5 - wag, -23, 1 + wag);
        QPainterPath body; body.moveTo(13, -2); body.cubicTo(8, 11, -11, 12, -11, -4); body.cubicTo(-9, -6, 10, -6, 13, -2); body.closeSubpath();
        QPainterPath key;
        qreal kw = 1.2 + std::abs(std::cos(t * 9.f)) * 3.4;
        key.moveTo(-3, 6); key.lineTo(-3, 10);
        key.addEllipse(QRectF(-3 - kw, 10, kw, 4.4));
        key.addEllipse(QRectF(-3, 10, kw, 4.4));
        QPainterPath ear = oval(3.5, 6, 3.6, 3.8);
        edge({tail, body, ear, key});
        line(tail, "E58B98", 1.8);
        line(key, "D9A02B", 1.7);
        fill(body, "9AA6B5");
        fill(ear, "B9C3CF");
        fill(oval(3.7, 5.8, 2.0, 2.2), "F0A9B4");
        c.setPen(Qt::NoPen); c.setBrush(hexColor("1D1D1F")); c.drawPath(oval(8, 1.6, 1.2, 1.4));
        fill(oval(13, -1.6, 1.4, 1.3), "E58B98");
        break;
    }
    case Plaything::Feather: {
        auto plume = [](qreal g, qreal l) {
            QPainterPath p;
            p.moveTo(0, 0);
            p.cubicTo(-6.5, -l * 0.35, -4, -l * 0.9, 0, -l);
            p.cubicTo(4, -l * 0.9, 6.5, -l * 0.35, 0, 0);
            p.closeSubpath();
            QTransform tr; tr.rotateRadians(g);
            return tr.map(p);
        };
        qreal f = std::sin(t * 11.f) * 0.06;
        QVector<QPainterPath> l = {plume(-0.62 - f, 15), plume(0.62 + f, 15), plume(0, 19)};
        QVector<QPainterPath> all = l; all.push_back(oval(0, 0, 2.8, 2.8));
        edge(all);
        const char* cols[3] = {"37A6A0", "F0A33A", "E0567A"};
        for (int i = 0; i < 3; ++i) fill(l[i], cols[i]);
        qreal angles[3] = {-0.62 - f, 0.62 + f, 0.0};
        for (qreal g : angles) {
            QPainterPath q; q.moveTo(0, 0); q.lineTo(std::sin(g) * 11, -std::cos(g) * 11);
            line(q, "FFFFFF", 0.9, 0.7f);
        }
        fill(oval(0, 0, 2.8, 2.8), "7A4B2E");
        break;
    }
    case Plaything::Fish: {
        qreal w = std::sin(t * 13.f) * 2.0;
        QPainterPath fin; fin.moveTo(-8, 0); fin.lineTo(-16.5, 6.5 + w); fin.quadTo(-12.5, w, -16.5, -6.5 + w); fin.closeSubpath();
        QPainterPath body; body.moveTo(14, 0); body.cubicTo(8, 10.5, -4, 9, -10, 0); body.cubicTo(-4, -9, 8, -10.5, 14, 0); body.closeSubpath();
        edge({fin, body});
        fill(fin, "F08A4B");
        fill(body, "4FA9D8");
        for (qreal x : {-4.5, -0.5, 3.5}) {
            QPainterPath st; st.moveTo(x, 4.6); st.quadTo(x + 2.6, 0, x, -4.6);
            line(st, "FFFFFF", 1.2, 0.75f);
        }
        QPainterPath eye; eye.moveTo(7.6, 3); eye.lineTo(10, 0.6); eye.moveTo(10, 3); eye.lineTo(7.6, 0.6);
        line(eye, "1D1D1F", 1.1);
        break;
    }
    default: {
        QString k = lookPalette(g_lookNow).accentHex;
        QPainterPath o = oval(0, 0, 8.5, 8.5);
        QPainterPath end; end.moveTo(6, -6); end.cubicTo(10, -11, 12, -1, 17, -5);
        edge({o, end});
        line(end, k, 1.5);
        fill(o, k);
        c.save();
        c.setClipPath(o);
        struct Arc { QPointF a, b, d; bool white; };
        const Arc arcs[] = {
            {{-2, -8}, {-6, -1}, {-1, 8}, false},
            {{2, -8}, {-1, -1}, {4, 7}, false},
            {{-8, 3}, {1, 8}, {8, 1}, true},
            {{-8, -1}, {1, 4}, {8, -2}, true},
            {{-7, -5}, {1, 0}, {7, -5}, true},
        };
        for (const auto& ar : arcs) {
            QPainterPath q; q.moveTo(ar.a); q.quadTo(ar.b, ar.d);
            line(q, ar.white ? "FFFFFF" : "000000", 1.0, ar.white ? 0.6f : 0.25f);
        }
        c.restore();
        break;
    }
    }
}

void drawPlaythingOnCanvas(QPainter& c, const Animator& a) {
    ToySpot s = playthingSpot(a.toy, a.toyTime);
    float h = a.heading, k = a.toyShow;
    auto on = [&](V3 v) -> QPointF {
        return {120.0 + double(v.x * std::cos(h) - v.y * std::sin(h)),
                58.0 + double((v.x * std::sin(h) + v.y * std::cos(h)) * 0.42f + v.z * 0.9075f)};
    };
    QPointF p = on(s.p), low = on({s.p.x, s.p.y, 0.f});
    qreal far = std::max(0.4, 1.0 - double(s.p.z) / 90.0);
    c.save();
    c.setPen(Qt::NoPen);
    c.setBrush(QColor(0, 0, 0, int(std::lround(0.15 * k * far * 255))));
    qreal w = (a.toy == Plaything::Fish) ? 26.0 : 19.0;
    c.drawEllipse(QRectF(low.x() - w / 2.0 * far + 2.0, low.y() - 4.0, w * far, 6.5 * far));
    c.restore();

    if (a.toy == Plaything::Feather) {
        QPointF top(120.0 + (p.x() - 120.0) * 0.45, double(CANVAS_H) - 4.0);
        auto at = [&](qreal q) { return QPointF(p.x() + (top.x() - p.x()) * q * q, p.y() + (top.y() - p.y()) * q); };
        for (int i = 0; i < 14; ++i) {
            qreal f = qreal(i) / 14.0, g = qreal(i + 1) / 14.0;
            c.setPen(QPen(hexColor("8A6A5A", float((1.0 - f) * 0.9 * k)), 1.3, Qt::SolidLine, Qt::RoundCap));
            c.drawLine(at(f), at(g));
        }
    }
    c.save();
    c.translate(p);
    c.scale(k * (s.back ? -1.0 : 1.0), k);
    c.rotate(double(s.turn) * (std::cos(h) <= 0.f ? -1.0 : 1.0) * 180.0 / PI);
    paintPlaything(a.toy, c, a.toyTime);
    c.restore();
}

QImage renderPlaythingTile(Plaything k, int sidePx) {
    QImage img(sidePx, sidePx, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter c(&img);
    c.setRenderHint(QPainter::Antialiasing, true);
    // Flip to Y-up coordinate space matching Swift
    c.translate(0, sidePx);
    c.scale(1, -1);
    qreal side = sidePx;
    qreal one = side / 38.0;
    if (k == Plaything::Any) {
        for (int i = 0; i < 4; ++i) {
            Plaything t = REAL_PLAYTHINGS[i];
            c.save();
            c.translate(side * (i % 2 == 0 ? 0.27 : 0.73), side * (i < 2 ? 0.74 : 0.25));
            c.scale(one * 0.52, one * 0.52);
            if (t == Plaything::Feather) c.translate(0, 9);
            paintPlaything(t, c, 0.1f);
            c.restore();
        }
    } else if (k == Plaything::None) {
        c.setPen(QPen(QColor(0, 0, 0, 90), 2.0 * (side / 46.0), Qt::SolidLine, Qt::RoundCap));
        c.setBrush(Qt::NoBrush);
        qreal pad = side * 0.26;
        c.drawEllipse(QRectF(pad, pad, side - 2 * pad, side - 2 * pad));
        c.drawLine(QPointF(side * 0.33, side * 0.33), QPointF(side * 0.67, side * 0.67));
    } else {
        c.translate(side / 2.0 + (k == Plaything::Mouse ? 3.0 : 0.0) * one,
                    side / 2.0 + (k == Plaything::Feather ? 9.0 : (k == Plaything::Mouse ? -3.0 : 0.0)) * one);
        c.scale(one * 1.05, one * 1.05);
        paintPlaything(k, c, 0.1f);
    }
    return img;
}

} // namespace cat
