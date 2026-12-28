#pragma once

#include "Pose.hpp"
#include "Style.hpp"
#include <QImage>
#include <QPixmap>
#include <QRectF>
#include <functional>

namespace cat {

class Sticker {
public:
    static QImage image(const Style& s);
    static void clearCache();
};

class Still {
public:
    static QImage image(const Style& s, Act act = Act::Idle, float t = 0.f,
                        float heading = -2.3f, double scale = 2.0,
                        QRectF crop = QRectF(0, 0, 240, 220),
                        float shadow = 1.f, bool bones = false,
                        std::function<void(Pose&)> tweak = nullptr);

    static QImage head(const Style& s, int px);
    static QImage badge(const Style& s, int px, Look look = g_lookNow);
    static QImage appIcon(const Style& s, int px, Look look = g_lookNow);

    static bool renderSheet(const QString& path);
    static bool renderHeroes(const QString& path);
    static bool renderToys(const QString& path);
    static bool renderSproutSheet(const QString& path);
};

class Thumbs {
public:
    static QPixmap pixmap(const Style& s, int side = 72);
    static void clearCache();
};

} // namespace cat
