#include "Pose.hpp"
#include "Lang.hpp"

#include <cstring>

namespace cat {

QString actId(Act a) {
    static const char* k[] = {
        "idle", "walk", "run", "sit", "loading", "sleep", "wake",
        "leftPaw", "rightPaw", "bothPaws", "drag", "fall", "purr",
        "stretch", "meow", "roll", "play"
    };
    return k[std::clamp(int(a), 0, ACT_COUNT - 1)];
}

QString actLabel(Act a) { return L("move." + actId(a)); }

std::optional<float> actDuration(Act a) {
    switch (a) {
    case Act::LeftPaw:
    case Act::RightPaw: return 0.42f;
    case Act::BothPaws: return 0.5f;
    case Act::Fall: return 2.6f;
    case Act::Purr: return 2.0f;
    case Act::Stretch: return 1.3f;
    case Act::Wake: return 0.9f;
    case Act::Meow: return 1.1f;
    default: return std::nullopt;
    }
}

const Pose& Pose::speed() {
    static const Pose p = [] {
        Pose x;
        V3 feet(1.5f), one(1.f);
        x.hip = one; x.chest = one; x.head = one * 0.82f;
        x.fl = feet; x.fr = feet; x.hl = feet; x.hr = feet; x.tailBase = one;
        x.headYaw = 0.8f; x.headPitch = 0.8f; x.headRoll = 0.7f; x.earBack = 0.95f;
        x.tailUp = 0.55f; x.tailCurl = 0.42f; x.tailSide = 0.5f; x.tailSideCurl = 0.4f;
        x.rollX = 0.8f; x.rollY = 0.8f; x.lift = 1.f; x.hipR = 1.f; x.chestR = 1.f;
        x.eyeOpen = 2.f; x.mouth = 1.4f; x.tuck = 1.2f; x.squash = 0.9f; x.tailWave = 0.6f;
        return x;
    }();
    return p;
}

const Pose& Pose::calm() {
    static const Pose p = [] {
        Pose x;
        V3 feet(1.f), body(0.68f);
        x.hip = body; x.chest = body; x.head = V3(0.55f);
        x.fl = feet; x.fr = feet; x.hl = feet; x.hr = feet; x.tailBase = V3(1.f);
        x.headYaw = 0.6f; x.headPitch = 0.5f; x.headRoll = 0.5f; x.earBack = 0.35f;
        x.tailUp = 0.75f; x.tailCurl = 0.7f; x.tailSide = 0.5f; x.tailSideCurl = 0.55f;
        x.rollX = 0.8f; x.rollY = 1.f; x.lift = 0.8f; x.hipR = 0.6f; x.chestR = 0.6f;
        x.eyeOpen = 1.f; x.mouth = 0.7f; x.tuck = 1.f; x.squash = 0.34f; x.tailWave = 1.f;
        return x;
    }();
    return p;
}

Pose Pose::still() {
    Pose p;
    std::memset(&p, 0, sizeof(Pose));
    return p;
}

void Pose::spring(Pose& a, Pose& v, const Pose& goal, float rate, float dt) {
    int steps = std::max(1, int(std::ceil(dt * 240.f)));
    float h = dt / float(steps);
    float* x = reinterpret_cast<float*>(&a);
    float* u = reinterpret_cast<float*>(&v);
    const float* g = reinterpret_cast<const float*>(&goal);
    const float* s = reinterpret_cast<const float*>(&speed());
    const float* c = reinterpret_cast<const float*>(&calm());
    constexpr int N = int(sizeof(Pose) / sizeof(float));
    for (int i = 0; i < N; ++i) {
        float w = rate * s[i];
        float ww = w * w * h;
        float denom = 1.f + 2.f * c[i] * w * h;
        for (int k = 0; k < steps; ++k) {
            u[i] = (u[i] + ww * (g[i] - x[i])) / denom;
            x[i] += u[i] * h;
        }
    }
}

bool Animator::finished() const {
    auto d = actDuration(act);
    return d.has_value() && t >= *d;
}

void Animator::play(Act a, bool restart) {
    if (a == act && !restart) return;
    if ((act == Act::Run && (a == Act::Idle || a == Act::Walk)) || act == Act::Roll) {
        motion.squash -= 2.6f;
    } else if (a == Act::Run) {
        motion.squash -= 1.6f;
    } else if (a == Act::Sit || a == Act::Sleep) {
        motion.squash -= 1.4f;
    } else if (a == Act::Meow || a == Act::Purr) {
        motion.squash += 1.8f;
    } else if (a == Act::BothPaws) {
        motion.squash += 2.4f;
    } else if (a == Act::Stretch || a == Act::Wake) {
        motion.squash += 1.f;
    }
    act = a;
    t = 0.f;
    if (a == Act::Play) toy = playthingPick(toys);
    if (a == Act::Roll) rollAngle = 0.f;
}

void Animator::snap() {
    pose = target();
    motion = Pose::still();
}

void Animator::seek(float x) {
    t = x;
    toyTime = x;
    toyShow = act == Act::Play ? 1.f : 0.f;
    time = x;
    phase = x * gait;
    rollAngle = x * rollSpeed;
    wind = act == Act::Run ? 1.f : (act == Act::Walk ? 0.45f : 0.f);
    snap();
}

void Animator::step(float dt) {
    time += dt;
    float windGoal = (act == Act::Run) ? 1.f : ((act == Act::Walk || act == Act::Drag) ? 0.45f : (act == Act::Fall ? 0.7f : 0.f));
    wind += (windGoal - wind) * (1.f - std::exp(-7.f * dt));
    auto d = actDuration(act);
    if (held && (act == Act::LeftPaw || act == Act::RightPaw || act == Act::BothPaws) && t > 0.16f) {
        t = 0.16f;
    } else {
        t += dt;
    }
    if (d && t > *d) t = *d;
    if (act == Act::Play) toyTime = t;
    toyShow += ((act == Act::Play ? 1.f : 0.f) - toyShow) * (1.f - std::exp(-(act == Act::Play ? 9.f : 16.f) * dt));
    phase = frac(phase + gait * dt);
    if (act == Act::Roll) rollAngle += rollSpeed * dt;
    if (time > blinkAt + 0.16f) blinkAt = time + randFloat(1.8f, 4.5f);
    if (time > twitchAt + 0.25f) twitchAt = time + randFloat(2.5f, 6.f);

    float rate = 19.f;
    switch (act) {
    case Act::LeftPaw:
    case Act::RightPaw:
    case Act::BothPaws: rate = 46.f; break;
    case Act::Walk:
    case Act::Run:
    case Act::Drag:
    case Act::Roll: rate = 34.f; break;
    case Act::Sleep:
    case Act::Sit:
    case Act::Loading: rate = 11.f; break;
    case Act::Play: rate = 24.f; break;
    default: rate = 19.f; break;
    }

    if (act != Act::Roll && std::abs(pose.rollY) > PI) {
        pose.rollY = wrapAngle(pose.rollY);
        motion.rollY = 0.f;
    }
    Pose goal = target();
    bool keepRoll = (act == Act::Roll);
    Pose::spring(pose, motion, goal, rate, std::min(dt, 0.05f));
    if (keepRoll) {
        pose.rollY = goal.rollY;
        motion.rollY = 0.f;
    }
    pose.squash = std::clamp(pose.squash, -0.22f, 0.2f);
    pose.eyeOpen = clamp01(pose.eyeOpen);
    pose.mouth = std::max(0.f, pose.mouth);
    pose.tuck = clamp01(pose.tuck);
    pose.earBack = std::clamp(pose.earBack, -0.15f, 1.f);
    if (act != Act::Roll) {
        pose.tailUp = std::max(-0.35f, pose.tailUp);
        pose.tailCurl = std::max(-0.12f, pose.tailCurl);
    }
}

EyeMode Animator::eyes() const {
    switch (act) {
    case Act::Sleep: return t > 0.8f ? EyeMode::Closed : EyeMode::Open;
    case Act::Purr:
    case Act::Meow: return EyeMode::Happy;
    case Act::Play: return playthingHappy(toy, t) ? EyeMode::Happy : EyeMode::Open;
    case Act::Fall: return EyeMode::Dizzy;
    case Act::Wake: return t < 0.55f ? EyeMode::Closed : EyeMode::Open;
    case Act::Stretch: return (t > 0.35f && t < 0.95f) ? EyeMode::Closed : EyeMode::Open;
    default: return EyeMode::Open;
    }
}

float Animator::spin() const {
    switch (act) {
    case Act::Purr: return smooth(t / 2.f) * TWO_PI;
    case Act::Fall: return smooth(t / 0.8f) * 4.f * PI;
    default: return 0.f;
    }
}

V3 Animator::foot(float p, float amp, float lift) const {
    p = frac(p);
    if (p < 0.55f) return {amp * (1.f - 2.f * p / 0.55f), 0.f, 0.f};
    float q = (p - 0.55f) / 0.45f;
    return {amp * (-1.f + 2.f * smooth(q)), 0.f, lift * std::sin(PI * q)};
}

Pose Animator::target() const {
    Pose p;
    float breathe = std::sin(time * 2.4f);
    switch (act) {
    case Act::Idle:
    case Act::Purr:
    case Act::Meow:
    case Act::LeftPaw:
    case Act::RightPaw:
    case Act::BothPaws:
        p.head.z += breathe * 0.7f;
        p.chest.z += breathe * 0.4f;
        p.tailUp += std::sin(time * 1.7f) * 0.14f;
        p.tailCurl += std::sin(time * 1.7f - 0.9f) * 0.1f;
        p.tailSide = std::sin(time * 1.1f) * 0.3f;
        break;
    case Act::Walk: walk(p); break;
    case Act::Run: run(p); break;
    case Act::Sit: sit(p); break;
    case Act::Play: playthingPose(toy, p, t); break;
    case Act::Loading:
        sit(p);
        p.headRoll = std::sin(time * 2.6f) * 0.2f;
        p.head.y = -std::sin(time * 2.6f) * 2.5f;
        break;
    case Act::Sleep:
        if (t < 0.45f) sit(p); else loaf(p);
        break;
    case Act::Wake:
        if (t < 0.12f) loaf(p); else if (t < 0.65f) bow(p);
        break;
    case Act::Stretch:
        if (t < 1.1f) { bow(p); p.tailUp += std::sin(time * 6.f) * 0.1f; }
        break;
    case Act::Drag: {
        walk(p);
        V3 hl = p.hl, hr = p.hr;
        bow(p);
        p.hl = hl; p.hr = hr;
        p.hip = {-13.f, 0.f, 35.f};
        p.chest = {15.f, 0.f, 24.f};
        p.head = {25.f, 0.f, 41.f};
        p.fl = {32.f, 5.f, 7.f};
        p.fr = {32.f, -5.f, 7.f};
        break;
    }
    case Act::Roll:
        p.hip = {-6.f, 0.f, 21.f}; p.chest = {6.f, 0.f, 23.f}; p.head = {9.f, 0.f, 27.f};
        p.hipR = 18.5f; p.chestR = 18.f;
        p.fl = {12.f, 5.f, 11.f}; p.fr = {12.f, -5.f, 11.f};
        p.hl = {3.f, 7.f, 7.f}; p.hr = {3.f, -7.f, 7.f};
        p.headPitch = -0.7f; p.earBack = 0.8f; p.tuck = 1.f;
        p.tailBase = {-13.f, 0.f, -4.f}; p.tailUp = -1.2f; p.tailCurl = 0.62f; p.tailWave = 0.f;
        p.rollY = rollAngle;
        break;
    case Act::Fall:
        p.tailUp = 0.5f;
        if (t < 0.8f) {
            run(p); p.head.z += 4.f;
        } else if (t < 2.15f) {
            float k = std::sin(time * 9.f) * 1.5f;
            p.rollX = PI * 0.9f; p.lift = 2.f;
            p.hip = {-16.f, 0.f, 33.f}; p.chest = {12.f, 0.f, 34.f};
            p.head = {34.f, 0.f, 37.f}; p.headPitch = -0.85f; p.headYaw = 0.35f * viewSide();
            p.fl = {14.f + k, 8.f, 1.f}; p.fr = {10.f - k, -8.f, 1.f};
            p.hl = {-20.f - k, 8.f, 1.f}; p.hr = {-16.f + k, -8.f, 1.f};
            p.tailUp = 0.f; p.tailCurl = 0.02f;
        } else {
            loaf(p); p.head.z += 8.f;
        }
        break;
    }

    switch (act) {
    case Act::LeftPaw:
    case Act::RightPaw:
    case Act::BothPaws: {
        bool both = (act == Act::BothPaws);
        float hit = 0.07f;
        if (t < hit) {
            V3 up{25.f, 0.f, 32.f};
            p.squash = 0.07f;
            if (both) {
                p.lift = 9.f;
                p.fl = up + V3{4.f, 6.f, -6.f};
                p.fr = up + V3{4.f, -6.f, -6.f};
                p.chest.z += 6.f;
                p.head += V3{0.f, 0.f, 5.f};
            } else {
                p.chest += V3{0.f, 0.f, 4.f};
                p.head += V3{-2.f, 0.f, 4.f};
                if (act == Act::LeftPaw) p.fl = up + V3{0.f, 7.f, 0.f};
                else p.fr = up + V3{0.f, -7.f, 0.f};
            }
        } else if (t < 0.3f) {
            p.chest = {16.f, 0.f, 26.f};
            p.head = {28.f, 0.f, 45.f};
            p.headPitch = 0.05f;
            if (both || act == Act::LeftPaw) p.fl = {32.f, 4.f, 5.f};
            if (both || act == Act::RightPaw) p.fr = {32.f, -4.f, 5.f};
            p.tailUp = 1.5f;
            p.squash = both ? -0.12f : -0.07f;
        }
        break;
    }
    case Act::Meow: {
        float k = smooth(t / 0.12f) * (1.f - smooth((t - 0.8f) / 0.25f));
        p.squash = 0.07f * k;
        p.headPitch = 0.24f + 0.3f * k;
        p.head.z += 3.f * k;
        p.mouth = k;
        p.earBack = 0.35f * k;
        break;
    }
    case Act::Purr: {
        p.head.y = std::sin(time * 40.f) * 0.5f;
        p.hip.y = -std::sin(time * 40.f) * 0.5f;
        p.headPitch = 0.22f;
        float f = phase;
        p.fl += foot(f, 3.f, 4.f);
        p.hr += foot(f, 3.f, 4.f);
        p.fr += foot(f + 0.5f, 3.f, 4.f);
        p.hl += foot(f + 0.5f, 3.f, 4.f);
        break;
    }
    default: break;
    }

    float look = wrapAngle(-PI * 0.5f - heading);
    if (act == Act::Sit || act == Act::Loading || act == Act::Sleep) {
        p.headYaw = std::clamp(look, -0.5f, 0.5f);
        p.tailSide *= viewSide();
        p.tailSideCurl *= viewSide();
    } else if (act == Act::Idle) {
        p.headYaw = std::clamp(look, -0.25f, 0.25f);
    }

    if (act == Act::Idle || act == Act::Walk || act == Act::Run) {
        float lean = push * 6.f;
        float bend = std::clamp(turnRate * 0.09f, -1.f, 1.f);
        p.chest.x -= lean * 0.4f;
        p.head.x -= lean;
        p.head.z -= std::abs(lean) * 0.3f;
        p.hip.z -= std::max(0.f, -lean) * 0.6f;
        p.earBack += std::max(0.f, push) * 0.5f;
        p.tailUp -= push * 0.12f;
        p.tailSide -= bend * 0.8f;
        p.tailSideCurl -= bend * 0.05f;
        p.headYaw += bend * 0.35f;
        p.headRoll -= bend * 0.16f;
        p.head.y += bend * 3.f;
        p.hip.y -= bend * 2.f;
    }

    if (act == Act::Idle || act == Act::Sit || act == Act::Walk || act == Act::Loading || act == Act::Play) {
        if (time > blinkAt) p.eyeOpen = 0.f;
        if (time > twitchAt) p.earBack += 0.3f;
    }
    return p;
}

void Animator::walk(Pose& p) const {
    float a = 11.f, w = phase * TWO_PI;
    p.fl += foot(phase, a, 8.f);
    p.hr += foot(phase + 0.08f, a, 7.f);
    p.fr += foot(phase + 0.5f, a, 8.f);
    p.hl += foot(phase + 0.58f, a, 7.f);
    float bob = std::sin(w * 2.f) * 1.6f;
    p.hip.z += bob; p.chest.z -= bob * 0.6f; p.head.z -= bob * 0.5f;
    p.head.x += std::sin(w * 2.f + 0.6f) * 0.9f;
    p.hip.y = std::sin(w) * 1.2f; p.chest.y = -std::sin(w) * 1.f;
    p.tailUp = 0.95f + std::sin(w * 2.f) * 0.07f;
    p.tailSide = std::sin(w) * 0.32f;
    p.tailCurl = 0.15f; p.tailWave = 0.14f;
    p.squash = std::sin(w * 2.f + 0.5f) * 0.022f;
    p.headRoll = std::sin(w) * 0.045f;
}

void Animator::run(Pose& p) const {
    float w = phase * TWO_PI, s = std::sin(w), c = std::cos(w);
    p.hip = {-18.f - s * 4.f, 0.f, 29.f + c * 4.f};
    p.chest = {12.f + s * 4.f, 0.f, 30.f - c * 3.f};
    p.head = {27.f + s * 3.f, 0.f, 50.f - c * 2.5f};
    p.lift = std::max(0.f, s) * 7.f;
    p.fl = {14.f + s * 20.f, 6.f, 5.f + std::max(0.f, c) * 9.f};
    p.fr = {14.f + std::sin(w - 0.5f) * 20.f, -6.f, 5.f + std::max(0.f, std::cos(w - 0.5f)) * 9.f};
    p.hl = {-17.f - s * 19.f, 6.5f, 5.f + std::max(0.f, -c) * 7.f};
    p.hr = {-17.f - std::sin(w - 0.4f) * 19.f, -6.5f, 5.f + std::max(0.f, -std::cos(w - 0.4f)) * 7.f};
    p.squash = s * 0.05f;
    p.tailUp = 0.6f + c * 0.2f; p.tailCurl = 0.07f + s * 0.05f; p.tailWave = 0.16f;
    p.earBack = 0.35f; p.hipR = 13.5f; p.chestR = 12.5f;
}

void Animator::sit(Pose& p) const {
    float b = std::sin(time * 2.1f);
    p.hip = {-8.f, 0.f, 17.f}; p.chest = {4.f, 0.f, 38.f + b * 0.5f}; p.head = {9.f, 0.f, 63.f + b * 0.8f};
    p.hipR = 18.5f + b * 0.2f; p.chestR = 14.5f;
    p.fl = {12.f, 5.f, 5.f}; p.fr = {12.f, -5.f, 5.f};
    p.hl = {5.f, 11.f, 5.f}; p.hr = {5.f, -11.f, 5.f};
    p.tailBase = {-13.f, 0.f, -10.f}; p.tailUp = -0.1f;
    p.tailCurl = 0.07f + std::max(0.f, std::sin(time * 1.3f)) * 0.09f;
    p.tailSide = 0.85f + std::sin(time * 0.9f) * 0.12f;
    p.tailSideCurl = 0.25f + std::sin(time * 0.9f - 0.8f) * 0.07f;
    p.tailWave = 0.f;
}

void Animator::loaf(Pose& p) const {
    float b = std::sin(time * 1.6f);
    p.hip = {-12.f, 0.f, 15.f + b * 0.5f}; p.chest = {6.f, 0.f, 14.f}; p.head = {17.f, 3.f, 20.f + b * 0.5f};
    p.hipR = 16.f + b * 0.5f; p.chestR = 14.f;
    p.fl = {14.f, 7.f, 5.f}; p.fr = {14.f, -7.f, 5.f};
    p.hl = {-6.f, 11.f, 5.f}; p.hr = {-6.f, -11.f, 5.f};
    p.headPitch = 0.1f; p.headRoll = 0.13f;
    p.tailBase = {-13.f, 0.f, -9.f}; p.tailUp = 0.f; p.tailCurl = 0.f;
    p.tailSide = 1.f; p.tailSideCurl = 0.42f; p.tailWave = 0.f;
}

void Animator::bow(Pose& p) const {
    p.hip = {-14.f, 0.f, 37.f}; p.chest = {15.f, 0.f, 19.f}; p.head = {24.f, 0.f, 34.f};
    p.headPitch = 0.2f;
    p.fl = {35.f, 6.f, 5.f}; p.fr = {35.f, -6.f, 5.f};
    p.tailUp = 1.2f; p.tailCurl = 0.1f;
}

} // namespace cat
