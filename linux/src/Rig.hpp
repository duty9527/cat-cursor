#pragma once

#include "Math.hpp"
#include "Pose.hpp"
#include "Style.hpp"
#include <QVector>

namespace cat {

constexpr float CANVAS_W = 240.f;
constexpr float CANVAS_H = 220.f;
constexpr V2 ORIGIN_U{120.f, 58.f};
constexpr float CAM_S = 0.42f;
constexpr float CAM_C = 0.9075f;
constexpr int MAX_PRIMS = 100;

struct alignas(16) Prim {
    V4 a;
    V4 b;
    V4 sh;
    V4 up;
    V4 info;
};

struct alignas(16) Uniforms {
    V4 view;
    V4 headC, headF, headL, headU;
    V4 fur, fur2, eye, pupil, outline;
    V4 line, inner, acc;
    V4 p1; // pattern, outline width, eye mode, eye open
    V4 p2; // mouth, spinner (-1 = none), nose, eye size
    V4 p3; // shadow alpha, pupil size, animal, unused
};

enum class Part : int {
    Body = 0, Neck, Head, Foreleg, Forelow, Hindleg, Hindlow,
    Paw, Ear, Tail, Acc, White, Muzzle
};

struct RigFrame {
    QVector<Prim> prims;
    Uniforms u{};
    V2 head{};
    V2 earTop{};
    V2 paw{};
    QVector<QVector<V2>> bones;
};

inline V2 projectGround(float x, float y) { return {x, y * CAM_S}; }

RigFrame buildRig(const Pose& pose, const Style& s, float heading,
                  EyeMode eyes, float spinner, float time,
                  float shadow = 1.f, float wind = 0.f);

} // namespace cat
