#include "Still.hpp"
#include "Effects.hpp"
#include "Follower.hpp"
#include "Lang.hpp"
#include "Powers.hpp"
#include "Renderer.hpp"
#include "Rig.hpp"
#include "Toys.hpp"

#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

namespace cat {

static QHash<QString, QImage> g_stickerCache;
static QHash<QString, QPixmap> g_thumbCache;

void Sticker::clearCache() { g_stickerCache.clear(); }

QImage Sticker::image(const Style& s) {
    QString key = QString("%1|%2|%3|%4").arg(s.emoji, s.imageFile, s.outline).arg(s.outlineWidth, 0, 'f', 2);
    if (auto it = g_stickerCache.find(key); it != g_stickerCache.end()) return it.value();

    constexpr int N = 360;
    QImage art(N, N, QImage::Format_ARGB32_Premultiplied);
    art.fill(Qt::transparent);
    {
        QPainter p(&art);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
        bool loaded = false;
        if (!s.imageFile.isEmpty()) {
            QImage raw(Lang::storeFolder() + "/" + s.imageFile);
            if (!raw.isNull()) {
                double k = std::min(300.0 / raw.width(), 300.0 / raw.height());
                double w = raw.width() * k, h = raw.height() * k;
                p.drawImage(QRectF(180.0 - w / 2.0, N - 30.0 - h, w, h), raw);
                loaded = true;
            }
        }
        if (!loaded) {
            QString txt = s.emoji.isEmpty() ? QString::fromUtf8("🐾") : s.emoji;
            QFont f;
            f.setFamilies({"Noto Color Emoji", "Twemoji", "Apple Color Emoji", "Sans Serif"});
            f.setPixelSize(215);
            p.setFont(f);
            p.drawText(QRectF(0, 0, N, N), Qt::AlignCenter, txt);
        }
    }

    QImage mask(N, N, QImage::Format_ARGB32_Premultiplied);
    mask.fill(Qt::transparent);
    {
        QPainter p(&mask);
        p.drawImage(0, 0, art);
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(0, 0, N, N, hexColor(s.outline));
    }

    QImage out(N, N, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    {
        QPainter p(&out);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        if (s.outlineWidth > 0.01f) {
            double r = 10.0 * s.outlineWidth;
            for (int i = 0; i < 32; ++i) {
                double g = double(i) / 32.0 * TWO_PI;
                p.drawImage(QPointF(std::cos(g) * r, std::sin(g) * r), mask);
            }
        }
        p.drawImage(0, 0, art);
    }

    if (g_stickerCache.size() > 30) g_stickerCache.clear();
    g_stickerCache.insert(key, out);
    return out;
}

QImage Still::image(const Style& s, Act act, float t, float heading, double scale,
                    QRectF crop, float shadow, bool bones, std::function<void(Pose&)> tweak) {
    int w = std::max(1, int(std::lround(crop.width() * scale)));
    int h = std::max(1, int(std::lround(crop.height() * scale)));
    QImage out(w, h, QImage::Format_RGBA8888_Premultiplied);
    out.fill(Qt::transparent);

    Animator a;
    a.heading = heading;
    if (act == Act::Walk) a.gait = 1.6f;
    else if (act == Act::Run) a.gait = 2.6f;
    a.play(act);
    a.seek(t);

    QPainter c(&out);
    c.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    // Map Y-up canvas [crop.x..crop.x+crop.w, crop.y..crop.y+crop.h] into top-down QImage [0..w, 0..h]
    c.translate(0, h);
    c.scale(scale, -scale);
    c.translate(-crop.x(), -crop.y());

    if (s.animal == Animal::Picture) {
        QImage st = Sticker::image(s);
        if (!st.isNull()) {
            c.save();
            c.translate(120, 46 + 120);
            c.scale(1, -1);
            c.drawImage(QRectF(-60, 0, 120, 120), st);
            c.restore();
        }
        return out;
    }

    Pose p = a.pose;
    if (tweak) tweak(p);
    RigFrame f = buildRig(p, s, heading + a.spin(), a.eyes(),
                          act == Act::Loading ? frac(t) : -1.f, t, shadow, a.wind);
    QImage glImg = OffscreenRenderer::instance().renderCat(f, crop, scale);
    if (!glImg.isNull()) {
        c.save();
        c.resetTransform();
        c.drawImage(0, 0, glImg);
        c.restore();
    }
    Effects::draw(c, a, f, s, bones);
    return out;
}

QImage Still::head(const Style& s, int px) {
    if (s.animal == Animal::Picture) {
        return Sticker::image(s).scaled(px, px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    double side = (s.animal == Animal::Bunny) ? 106.0 : (s.animal == Animal::Sprout ? 116.0 : 78.0);
    double y = (s.animal == Animal::Sprout) ? 62.0 : (58.0 + 34.0);
    return image(s, Act::Sit, 0.f, -1.75f, double(px) / side,
                 QRectF(120.0 - side / 2.0, y, side, side), 0.f, false,
                 [](Pose& p) { p.headPitch = 0.3f; p.headRoll = 0.1f; p.eyeOpen = 1.f; p.earBack = 0.f; });
}

QImage Still::badge(const Style& s, int px, Look look) {
    QImage out(px, px, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter c(&out);
    c.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QRectF r(0, 0, px, px);
    QPainterPath clip; clip.addEllipse(r);
    c.setClipPath(clip);
    c.fillRect(r, hexColor(lookPalette(look).badgeHex));
    if (s.animal == Animal::Picture) {
        QImage st = Sticker::image(s);
        if (!st.isNull()) c.drawImage(r.adjusted(px * 0.12, px * 0.12, -px * 0.12, -px * 0.12), st);
    } else {
        double side = (s.animal == Animal::Bunny) ? 124.0 : (s.animal == Animal::Sprout ? 124.0 : 96.0);
        double y = (s.animal == Animal::Bunny) ? 78.0 : (s.animal == Animal::Sprout ? 58.0 : 74.0);
        QImage img = image(s, Act::Sit, 0.f, -1.75f, double(px) / side,
                           QRectF(120.0 - side / 2.0, y, side, side), 0.f, false,
                           [](Pose& p) { p.headPitch = 0.3f; p.headRoll = 0.1f; p.eyeOpen = 1.f; p.earBack = 0.f; p.tailSide = 0.f; p.tailUp = 0.f; });
        c.drawImage(r, img);
    }
    return out;
}

QImage Still::appIcon(const Style& s, int px, Look look) {
    QImage out(px, px, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter c(&out);
    c.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    double S = double(px) / 1024.0;
    c.scale(S, S);
    QRectF r(100, 100, 824, 824);
    QPainterPath path; path.addRoundedRect(r, 186, 186);
    c.setClipPath(path);
    auto pal = lookPalette(look);
    QLinearGradient g(0, 100, 0, 924);
    g.setColorAt(0, hexColor(pal.iconTopHex));
    g.setColorAt(1, hexColor(pal.iconBotHex));
    c.fillRect(r, g);
    if (s.animal == Animal::Picture) {
        QImage st = Sticker::image(s);
        if (!st.isNull()) c.drawImage(r.adjusted(110, 110, -110, -110), st);
    } else {
        double side = (s.animal == Animal::Bunny) ? 132.0 : (s.animal == Animal::Sprout ? 126.0 : 95.0);
        double y = (s.animal == Animal::Sprout) ? 58.0 : (58.0 + 22.0);
        QImage img = image(s, Act::Sit, 0.f, -1.85f, 824.0 * S / side,
                           QRectF(120.0 - side / 2.0, y, side, side), 0.f, false,
                           [](Pose& p) { p.headRoll = 0.1f; p.headPitch = 0.3f; p.tailSide = 0.f; p.tailUp = 0.f; p.eyeOpen = 1.f; p.earBack = 0.f; });
        c.drawImage(r, img);
    }
    return out;
}

bool Still::renderSheet(const QString& path) {
    const std::vector<std::pair<Act, std::vector<float>>> acts = {
        {Act::Idle, {0, 0.6f, 1.2f, 1.7f}}, {Act::Walk, {0, 0.15f, 0.3f, 0.45f}},
        {Act::Run, {0, 0.1f, 0.2f, 0.3f}}, {Act::Sit, {0, 0.8f, 1.6f, 2.4f}},
        {Act::Loading, {0, 0.4f, 0.9f, 1.3f}}, {Act::Sleep, {0.6f, 1.5f, 2.4f, 3.3f}},
        {Act::LeftPaw, {0.03f, 0.12f, 0.2f, 0.4f}}, {Act::RightPaw, {0.03f, 0.12f, 0.2f, 0.4f}},
        {Act::BothPaws, {0.03f, 0.12f, 0.2f, 0.4f}}, {Act::Fall, {0.2f, 0.5f, 1.4f, 2.4f}},
        {Act::Purr, {0.2f, 0.7f, 1.0f, 1.5f}}, {Act::Stretch, {0.1f, 0.3f, 0.6f, 1.0f}},
        {Act::Meow, {0.08f, 0.3f, 0.6f, 1.0f}}, {Act::Roll, {0, 0.3f, 0.7f, 1.0f}},
        {Act::Drag, {0, 0.2f, 0.4f, 0.6f}}, {Act::Wake, {0.05f, 0.3f, 0.5f, 0.8f}}
    };
    constexpr int cw = 200, chh = 184, W = cw * 8, H = chh * 13;
    QImage out(W, H, QImage::Format_ARGB32_Premultiplied);
    out.fill(hexColor("E8E8E8"));
    QPainter p(&out);
    auto put = [&](const QImage& i, int col, int row) {
        if (!i.isNull()) p.drawImage(QRect(col * cw, row * chh, cw, chh), i);
    };
    const auto& b = Style::builtins();
    for (int n = 0; n < int(acts.size()); ++n)
        for (int k = 0; k < int(acts[n].second.size()); ++k)
            put(image(b[0], acts[n].first, acts[n].second[k], -2.3f, 1.0), (n % 2) * 4 + k, n / 2);
    for (int k = 0; k < 8; ++k) put(image(b[0], Act::Walk, 0.2f, k * PI / 4.f, 1.0), k, 8);
    for (int k = 0; k < 8; ++k) put(image(b[1], Act::Walk, 0.2f, k * PI / 4.f, 1.0), k, 9);
    for (int k = 0; k < 12; ++k) put(image(b[k], k < 8 ? Act::Idle : Act::Sit, 0.f, -2.3f, 1.0), k % 8, 10 + k / 8);
    for (int k = 0; k < 4; ++k) put(image(b[k + 6], Act::Walk, 0.2f, -0.6f, 1.0), 4 + k, 11);
    const Act rActs[4] = {Act::Sit, Act::Sleep, Act::Meow, Act::Run};
    for (int k = 0; k < 8; ++k) {
        put(image(b[k + 2 > 10 ? k : k + 2], rActs[k % 4], k % 4 == 2 ? 0.3f : 1.5f, -2.3f, 1.0,
                  QRectF(0, 0, 240, 220), 1.f, k == 7), k, 12);
    }
    return out.save(path, "PNG");
}

bool Still::renderHeroes(const QString& path) {
    QVector<Style> list;
    for (const auto& s : Style::builtins())
        if (s.power != Power::None) list.push_back(s);
    int W = 1560, H = 260 * list.size();
    double k = 0.9;
    QImage out(W, H, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    for (int n = 0; n < list.size(); ++n) {
        const auto& s = list[n];
        int yTop = n * 260;
        p.fillRect(0, yTop, 1040, 260, hexColor("F4F4F2"));
        p.fillRect(1040, yTop, 520, 260, hexColor("23252B"));
        for (int col = 0; col < 3; ++col) {
            Follower f; Powers pw; f.size = k; f.jump({60, 90});
            double dt = 1.0 / 60.0;
            int end = (col == 1) ? 70 : 34;
            for (int i = 0; i < end; ++i) {
                MouseSample m;
                m.p = (col == 1) ? QPointF(260, 90) : QPointF(60 + i * 12.5, 95 + 45 * std::sin(i * 0.12));
                if (col == 1) { m.leftClicks = (i == 60) ? 1 : 0; if (i == 0) f.jump({230, 90}); }
                f.step(dt, m);
                double h = f.anim.heading;
                pw.step(dt, s.power, s, f.pos, k, f.anim.act, f.cue,
                        {f.pos.x() + std::cos(h) * 33 * k, f.pos.y() + std::sin(h) * 14 * k});
            }
            QRectF view(0, 0, 520, 260);
            QImage spImg = OffscreenRenderer::instance().renderSparks(pw.sparks(s, k), view, 1.0);
            if (!spImg.isNull()) p.drawImage(col * 520, yTop, spImg);
            const auto& a = f.anim;
            RigFrame r = buildRig(a.pose, s, a.heading, a.eyes(), -1.f, a.time, 1.f, a.wind);
            QImage cImg = OffscreenRenderer::instance().renderCat(r, QRectF(0, 0, 240, 220), k);
            if (!cImg.isNull()) {
                double dx = col * 520 + f.pos.x() - 120 * k;
                double dy = yTop + 260 - (f.pos.y() - 58 * k + 220 * k);
                p.drawImage(QRectF(dx, dy, 240 * k, 220 * k), cImg);
            }
        }
    }
    return out.save(path, "PNG");
}

bool Still::renderToys(const QString& path) {
    constexpr int cw = 200, chh = 184, cols = 18;
    int W = cw * 9, H = chh * int(REAL_PLAYTHINGS.size()) * 4;
    QImage out(W, H, QImage::Format_ARGB32_Premultiplied);
    out.fill(hexColor("F4F4F2"));
    QPainter p(&out);
    const int pick[4] = {1, 0, 8, 4};
    for (int n = 0; n < int(REAL_PLAYTHINGS.size()); ++n) {
        for (int side = 0; side < 2; ++side) {
            Animator a;
            const Style& s = Style::builtins()[pick[(n + side) % 4]];
            a.heading = (side == 0) ? -2.35f : -0.8f;
            a.toys = REAL_PLAYTHINGS[n];
            a.play(Act::Sit); a.snap(); a.play(Act::Play);
            for (int k = 0; k < cols; ++k) {
                for (int step = 0; step < 21; ++step) a.step(1.f / 60.f);
                RigFrame f = buildRig(a.pose, s, a.heading, a.eyes(), -1.f, a.time);
                int row = (n * 2 + side) * 2 + k / 9;
                QRect dst((k % 9) * cw, row * chh, cw, chh);
                QImage glImg = OffscreenRenderer::instance().renderCat(f, QRectF(0, 0, 240, 220), 1.0);
                p.save();
                if (!glImg.isNull()) p.drawImage(dst, glImg);
                p.translate(dst.x(), dst.y() + dst.height());
                p.scale(double(cw) / 240.0, -double(chh) / 220.0);
                Effects::draw(p, a, f, s);
                p.restore();
            }
        }
    }
    return out.save(path, "PNG");
}

bool Still::renderSproutSheet(const QString& path) {
    Lang::use("zh-Hans");
    Style sp = Style::builtins().last();
    for (const auto& b : Style::builtins()) if (b.id == "sprout") { sp = b; break; }
    constexpr int cw = 220, chh = 202, cols = 8, rows = 4;
    QImage out(cw * cols, chh * rows, QImage::Format_ARGB32_Premultiplied);
    out.fill(hexColor("ECECE8"));
    QPainter p(&out);
    auto put = [&](const QImage& i, int col, int row) {
        if (!i.isNull()) p.drawImage(QRect(col * cw, row * chh, cw, chh), i);
    };
    // Row 0: 8 compass directions standing
    for (int k = 0; k < 8; ++k) put(image(sp, Act::Idle, 0.f, -PI * 0.5f + k * PI / 4.f, 1.5), k, 0);
    // Row 1: Walk, Run, Sit, Loading, Sleep, LeftPaw, RightPaw, BothPaws
    const std::pair<Act, float> r1[8] = {
        {Act::Walk, 0.15f}, {Act::Run, 0.12f}, {Act::Sit, 0.8f}, {Act::Loading, 0.4f},
        {Act::Sleep, 1.8f}, {Act::LeftPaw, 0.14f}, {Act::RightPaw, 0.14f}, {Act::BothPaws, 0.14f}
    };
    for (int k = 0; k < 8; ++k) put(image(sp, r1[k].first, r1[k].second, -1.9f, 1.5), k, 1);
    // Row 2: Drag, Roll, Fall, Purr, Stretch, Meow, Play(yarn), Bones
    const std::pair<Act, float> r2[8] = {
        {Act::Drag, 0.2f}, {Act::Roll, 0.4f}, {Act::Fall, 1.4f}, {Act::Purr, 0.7f},
        {Act::Stretch, 0.5f}, {Act::Meow, 0.35f}, {Act::Play, 0.3f}, {Act::Idle, 0.f}
    };
    for (int k = 0; k < 8; ++k) put(image(sp, r2[k].first, r2[k].second, -1.9f, 1.5, QRectF(0, 0, 240, 220), 1.f, k == 7), k, 2);
    // Row 3: High-res front close-up, Head (tray), Badge, AppIcon, Santa, Bow, Cape, Blue recolor
    put(image(sp, Act::Idle, 0.f, -PI * 0.5f, 4.0, QRectF(56, 46, 134, 128)), 0, 3);
    p.drawImage(QRect(1 * cw + 30, 3 * chh + 21, 160, 160), head(sp, 160));
    p.drawImage(QRect(2 * cw + 30, 3 * chh + 21, 160, 160), badge(sp, 160, Look::Yarn));
    p.drawImage(QRect(3 * cw + 30, 3 * chh + 21, 160, 160), appIcon(sp, 160, Look::Yarn));
    Style spSanta = sp; spSanta.accessory = Accessory::Santa; put(image(spSanta, Act::Idle, 0.f, -1.75f, 1.5), 4, 3);
    Style spBow = sp; spBow.accessory = Accessory::Bow; spBow.accessoryColor = "D8392F"; put(image(spBow, Act::Idle, 0.f, -1.75f, 1.5), 5, 3);
    Style spCape = sp; spCape.accessory = Accessory::Cape; spCape.accessoryColor = "E8352B"; put(image(spCape, Act::Run, 0.15f, -0.5f, 1.5), 6, 3);
    Style spBlue = sp; spBlue.fur = "3E8EDE"; spBlue.inner = "153A66"; put(image(spBlue, Act::Idle, 0.f, -1.75f, 1.5), 7, 3);
    return out.save(path, "PNG");
}

void Thumbs::clearCache() { g_thumbCache.clear(); }

QPixmap Thumbs::pixmap(const Style& s, int side) {
    QString key = QString("%1|%2|%3|%4|%5|%6|%7|%8|%9|%10|%11|%12|%13|%14|%15|%16|%17")
                      .arg(side).arg(int(s.animal)).arg(int(s.pattern))
                      .arg(s.fur, s.fur2, s.eye, s.pupil, s.outline, s.inner, s.accent, s.accessoryColor)
                      .arg(int(s.accessory)).arg(s.nose).arg(int(s.chub * 100)).arg(int(s.head * 100))
                      .arg(int(s.ears * 100)).arg(s.emoji + "|" + s.imageFile + "|" + QString::number(int(s.outlineWidth * 100)));
    if (auto it = g_thumbCache.find(key); it != g_thumbCache.end()) return it.value();
    if (g_thumbCache.size() > 240) g_thumbCache.clear();

    QRectF crop = (s.animal == Animal::Picture) ? QRectF(52, 40, 136, 136)
                : (s.animal == Animal::Sprout)  ? QRectF(42, 40, 156, 156)
                                                : QRectF(52, 38, 142, 142);
    QImage img = Still::image(s, Act::Idle, 0.f, -2.2f, 2.0 * side / crop.width(), crop);
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(2.0);
    g_thumbCache.insert(key, pm);
    return pm;
}

} // namespace cat
