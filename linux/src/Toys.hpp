#pragma once

#include "Math.hpp"
#include <QImage>
#include <QPainter>
#include <QString>
#include <array>

namespace cat {

struct Pose;
class Animator;

enum class Plaything : int { None = 0, Any, Yarn, Mouse, Feather, Fish };
constexpr int PLAYTHING_COUNT = 6;

QString playthingId(Plaything t);
Plaything playthingFromId(const QString& s);
QString playthingLabel(Plaything t);
Plaything playthingPick(Plaything t);
bool playthingIsReal(Plaything t);
constexpr std::array<Plaything, 4> REAL_PLAYTHINGS = {
    Plaything::Yarn, Plaything::Mouse, Plaything::Feather, Plaything::Fish
};

struct ToySpot {
    V3 p{42.f, 0.f, 8.f};
    float turn = 0.f;
    bool back = false;
};

ToySpot playthingSpot(Plaything toy, float t);
void playthingPose(Plaything toy, Pose& p, float t);
bool playthingHappy(Plaything toy, float t);

// QPainter drawing in Y-up canvas coordinates (240x220, origin bottom-left)
void drawPlaythingOnCanvas(QPainter& p, const Animator& a);
void paintPlaything(Plaything toy, QPainter& p, float t);
QImage renderPlaythingTile(Plaything toy, int sidePx);

} // namespace cat
