#pragma once

#include <QColor>
#include <QString>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

namespace cat {

constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 6.28318530717958647692f;

struct V2 {
    float x = 0.f, y = 0.f;
    constexpr V2() = default;
    constexpr V2(float x_, float y_) : x(x_), y(y_) {}
    constexpr V2 operator+(const V2& o) const { return {x + o.x, y + o.y}; }
    constexpr V2 operator-(const V2& o) const { return {x - o.x, y - o.y}; }
    constexpr V2 operator*(float s) const { return {x * s, y * s}; }
    constexpr V2 operator/(float s) const { return {x / s, y / s}; }
    V2& operator+=(const V2& o) { x += o.x; y += o.y; return *this; }
    V2& operator-=(const V2& o) { x -= o.x; y -= o.y; return *this; }
    bool operator==(const V2& o) const { return x == o.x && y == o.y; }
    bool operator!=(const V2& o) const { return !(*this == o); }
};

struct V3 {
    float x = 0.f, y = 0.f, z = 0.f;
    constexpr V3() = default;
    constexpr explicit V3(float s) : x(s), y(s), z(s) {}
    constexpr V3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    constexpr V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr V3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr V3 operator/(float s) const { return {x / s, y / s, z / s}; }
    V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    V3& operator-=(const V3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
};

struct alignas(16) V4 {
    float x = 0.f, y = 0.f, z = 0.f, w = 0.f;
    constexpr V4() = default;
    constexpr V4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr V4(const V3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    V4& operator-=(const V4& o) { x -= o.x; y -= o.y; z -= o.z; w -= o.w; return *this; }
};

inline float dot(const V2& a, const V2& b) { return a.x * b.x + a.y * b.y; }
inline float dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(const V2& v) { return std::hypot(v.x, v.y); }
inline float len(const V3& v) { return std::sqrt(dot(v, v)); }
inline V3 normalize(const V3& v) { float l = len(v); return l > 1e-8f ? v / l : V3(0, 0, 0); }
inline V3 cross(const V3& a, const V3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline V3 mix(const V3& a, const V3& b, float t) { return a + (b - a) * t; }
inline float clamp01(float x) { return std::clamp(x, 0.f, 1.f); }
inline float smooth(float x) { float t = clamp01(x); return t * t * (3.f - 2.f * t); }
inline float frac(float x) { return x - std::floor(x); }
inline float wrapAngle(float a) {
    float x = std::fmod(a, TWO_PI);
    if (x > PI) x -= TWO_PI;
    if (x < -PI) x += TWO_PI;
    return x;
}

inline std::mt19937& rng() {
    static thread_local std::mt19937 gen(std::random_device{}());
    return gen;
}
inline float randFloat(float a, float b) {
    return std::uniform_real_distribution<float>(a, b)(rng());
}
inline double randDouble(double a, double b) {
    return std::uniform_real_distribution<double>(a, b)(rng());
}
inline int randInt(int a, int b) {
    return std::uniform_int_distribution<int>(a, b)(rng());
}
inline bool randBool() { return randInt(0, 1) == 1; }

inline QColor hexColor(const QString& hex, float alpha = 1.f) {
    bool ok = false;
    uint32_t v = hex.toUInt(&ok, 16);
    if (!ok) v = 0;
    return QColor(int((v >> 16) & 255), int((v >> 8) & 255), int(v & 255),
                  std::clamp(int(std::lround(alpha * 255.f)), 0, 255));
}

inline QString toHex(const QColor& c) {
    return QString("%1%2%3")
        .arg(c.red(), 2, 16, QChar('0'))
        .arg(c.green(), 2, 16, QChar('0'))
        .arg(c.blue(), 2, 16, QChar('0'))
        .toUpper();
}

inline V4 hexRgba(const QString& hex, float alpha = 1.f) {
    bool ok = false;
    uint32_t v = hex.toUInt(&ok, 16);
    if (!ok) v = 0;
    return V4(float((v >> 16) & 255) / 255.f,
              float((v >> 8) & 255) / 255.f,
              float(v & 255) / 255.f,
              alpha);
}

inline float luma(const QString& hex) {
    V4 c = hexRgba(hex);
    return 0.3f * c.x + 0.59f * c.y + 0.11f * c.z;
}

} // namespace cat
