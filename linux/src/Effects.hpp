#pragma once

#include "Pose.hpp"
#include "Rig.hpp"
#include "Style.hpp"
#include <QImage>
#include <QPainter>

namespace cat {

class Effects {
public:
    static bool active(const Animator& a);

    // Draws extras (toys, tap lines, Zzz, speech bubble, hearts, stars, bones)
    // onto a QPainter whose current coordinate system is Y-up (240x220).
    static void draw(QPainter& c, const Animator& a, const RigFrame& f, const Style& s, bool bones = false);

    // Draws a sticker character (emoji or user photo) with squash/bounce/shadow
    // onto a Y-up (240x220) canvas.
    static void drawSticker(QPainter& c, const Animator& a, const Style& s);

    // Draws the throwable yarn ball (64x64 Y-up canvas).
    static void drawYarnBall(QPainter& c, float spin);
};

} // namespace cat
