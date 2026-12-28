#pragma once

#include "Math.hpp"
#include "Pose.hpp"
#include "Style.hpp"
#include <QPointF>
#include <QVector>
#include <optional>

namespace cat {

enum class Glow : int { Bolt = 0, Flame, Flake, Star, Ring, Smoke, Rock, Core };

struct alignas(16) Spark {
    V4 ab;
    V4 color;
    V4 shape; // radius a, radius b, kind, turn
};

class Powers {
public:
    bool empty() const;
    void clear();

    void step(double dt, Power power, const Style& s, QPointF feet, double k,
              Act act, std::optional<Act> cue, QPointF paw,
              QPointF drift = {0, 0}, bool quiet = false);

    QVector<Spark> sparks(const Style& s, double k) const;

private:
    struct Bit {
        QPointF p, v;
        double age = 0.0, life = 0.5;
        double r = 5.0, grow = 0.0, turn = 0.0, spin = 0.0;
        Glow kind = Glow::Flame;
        V4 color;
        double fall = 0.0;
        double floor = -1e12;
    };
    struct Arc {
        QVector<QPointF> pts;
        double age = 0.0, life = 0.2, w = 2.0;
        V4 color;
    };
    struct TrailPt {
        QPointF p;
        double t = 0.0;
        bool on = false;
    };

    QVector<Bit> bits;
    QVector<Arc> arcs;
    QVector<TrailPt> trail;
    double clock = 0.0, owed = 0.0, nextIdle = 1.5, strandAt = 0.0;
    QVector<QVector<double>> strands;
    Power kind = Power::None;

    void flame(QPointF p, double k, const V4& a, const V4& b);
    void smoke(QPointF p, double k, const V4& a, const V4& b);
    void rock(QPointF p, double k, QPointF v, double floor, const V4& c);
    void arc(QPointF a, QPointF b, double w, double life, const V4& c, double k);
    void burst(QPointF p, double k, const V4& a, const V4& b, double big, double floor);
};

} // namespace cat
