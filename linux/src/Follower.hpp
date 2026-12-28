#pragma once

#include "Math.hpp"
#include "Pose.hpp"
#include "Toys.hpp"
#include <QPointF>
#include <QVector>
#include <optional>

namespace cat {

struct MouseSample {
    QPointF p{0, 0}; // world points, Y-up
    bool left = false, right = false, other = false;
    int leftClicks = 0, rightClicks = 0, otherClicks = 0;
    double scroll = 0.0;
    std::optional<float> volume;
    bool busy = false, small = false, typed = false;
};

class Follower {
public:
    Animator anim;
    QPointF pos{400, 400};
    double size = 1.0;
    bool allowSleep = true;
    Plaything toy = Plaything::None;

    double shrink = 1.0;
    double idle = 0.0;
    double gap = 0.0;
    std::optional<Act> cue;
    double calm = 0.0;

    void step(double dt, const MouseSample& m);
    void jump(QPointF p);

private:
    std::optional<QPointF> last;
    std::optional<QPointF> trail;
    double velocity = 0.0;
    float wanted = -2.3f;
    std::optional<QPointF> downAt;
    bool dragging = false;
    double scrollIdle = 9.0;
    struct Reversal { double at; double speed; };
    QVector<Reversal> reversals;
    double dirX = 0.0, runX = 0.0, runStart = 0.0;
    double clock = 0.0, cooldown = 0.0, nextStretch = 14.0;
    double playFrom = 12.0, playFor = 15.0;
};

} // namespace cat
