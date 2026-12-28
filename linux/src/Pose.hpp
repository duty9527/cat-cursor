#pragma once

#include "Math.hpp"
#include "Toys.hpp"
#include <QString>
#include <optional>

namespace cat {

enum class Act : int {
    Idle = 0, Walk, Run, Sit, Loading, Sleep, Wake,
    LeftPaw, RightPaw, BothPaws, Drag, Fall, Purr,
    Stretch, Meow, Roll, Play
};
constexpr int ACT_COUNT = 17;

QString actId(Act a);
QString actLabel(Act a);
std::optional<float> actDuration(Act a);

struct Pose {
    V3 hip{-17.f, 0.f, 33.f};
    V3 chest{11.f, 0.f, 34.f};
    V3 head{23.f, 0.f, 58.f};
    V3 fl{13.f, 7.f, 5.f};
    V3 fr{13.f, -7.f, 5.f};
    V3 hl{-20.f, 7.5f, 5.f};
    V3 hr{-20.f, -7.5f, 5.f};
    V3 tailBase{-11.f, 0.f, 7.f};
    float headYaw = 0.f, headPitch = 0.24f, headRoll = 0.f, earBack = 0.f;
    float tailUp = 0.98f, tailCurl = 0.135f, tailSide = 0.f, tailSideCurl = 0.f;
    float rollX = 0.f, rollY = 0.f, lift = 0.f, hipR = 14.5f;
    float chestR = 13.5f, eyeOpen = 1.f, mouth = 0.f, tuck = 0.f;
    float squash = 0.f, tailWave = 0.1f;

    static const Pose& speed();
    static const Pose& calm();
    static Pose still();
    static void spring(Pose& a, Pose& v, const Pose& goal, float rate, float dt);
};
static_assert(sizeof(Pose) == 42 * sizeof(float), "Pose must be tightly packed floats");

enum class EyeMode : int { Open = 0, Happy = 1, Closed = 2, Dizzy = 3 };

class Animator {
public:
    Act act = Act::Idle;
    float t = 0.f;
    float time = 0.f;
    Pose pose{};
    Pose motion = Pose::still();
    float turnRate = 0.f;
    float push = 0.f;
    float heading = -2.3f;
    float phase = 0.f;
    float gait = 1.3f;
    bool held = false;
    float rollAngle = 0.f;
    float rollSpeed = 5.f;
    float loudness = 0.7f;
    float wind = 0.f;
    Plaything toys = Plaything::Yarn;
    Plaything toy = Plaything::Yarn;
    float toyTime = 0.f;
    float toyShow = 0.f;

    bool finished() const;
    void play(Act a, bool restart = false);
    void snap();
    void seek(float x);
    void step(float dt);
    EyeMode eyes() const;
    float spin() const;

private:
    float blinkAt = 2.f;
    float twitchAt = 3.f;

    float viewSide() const { return std::cos(heading) <= 0.f ? 1.f : -1.f; }
    V3 foot(float p, float amp, float lift) const;
    Pose target() const;
    void walk(Pose& p) const;
    void run(Pose& p) const;
    void sit(Pose& p) const;
    void loaf(Pose& p) const;
    void bow(Pose& p) const;
};

} // namespace cat
