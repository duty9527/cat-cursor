#include "Powers.hpp"

namespace cat {

bool Powers::empty() const {
    if (!bits.isEmpty() || !arcs.isEmpty()) return false;
    for (const auto& tp : trail)
        if (tp.on) return false;
    return true;
}

void Powers::clear() {
    bits.clear();
    arcs.clear();
    trail.clear();
}

void Powers::step(double dt, Power power, const Style& s, QPointF feet, double k,
                  Act act, std::optional<Act> cue, QPointF paw,
                  QPointF drift, bool quiet) {
    if (power != kind) { clear(); kind = power; }
    clock += dt;
    V4 mainC = hexRgba(s.accent);
    V4 secondC = hexRgba(s.accessoryColor);

    for (auto& b : bits) {
        b.age += dt;
        b.v.ry() -= b.fall * k * dt;
        b.p.rx() += (b.v.x() + drift.x()) * dt;
        b.p.ry() += (b.v.y() + drift.y()) * dt;
        if (b.fall > 0.0 && b.p.y() < b.floor) {
            b.p.setY(b.floor);
            b.v.ry() *= -0.35;
            b.v.rx() *= 0.6;
        }
        double f = std::exp(-2.2 * dt);
        b.v.rx() *= f;
        if (b.fall == 0.0) b.v.ry() *= f;
        b.r += b.grow * k * dt;
        b.turn += b.spin * dt;
    }
    bits.erase(std::remove_if(bits.begin(), bits.end(),
                              [](const Bit& b) { return b.age >= b.life || b.r <= 0.0; }),
               bits.end());

    for (auto& a : arcs) {
        a.age += dt;
        for (auto& pt : a.pts) { pt.rx() += drift.x() * dt; pt.ry() += drift.y() * dt; }
    }
    arcs.erase(std::remove_if(arcs.begin(), arcs.end(),
                              [](const Arc& a) { return a.age >= a.life; }),
               arcs.end());

    for (auto& tp : trail) { tp.p.rx() += drift.x() * dt; tp.p.ry() += drift.y() * dt; }
    trail.erase(std::remove_if(trail.begin(), trail.end(),
                               [&](const TrailPt& tp) { return clock - tp.t > 0.34; }),
                trail.end());

    if (power == Power::None || quiet) return;

    QPointF last = trail.isEmpty() ? feet : trail.last().p;
    double dx = feet.x() - last.x(), dy = feet.y() - last.y();
    double dist = std::hypot(dx, dy);
    double speed = dist / std::max(dt, 0.001) / k;
    bool fast = (act == Act::Run) || ((act == Act::Drag || act == Act::Walk) && speed > 170.0);
    trail.push_back({feet, clock, fast});
    QPointF body(feet.x(), feet.y() + 30.0 * k);

    if (fast && power != Power::Lightning && dist < 600.0) {
        double div = (power == Power::Fire ? 3.2 : (power == Power::Shadow ? 4.5 : 6.0));
        owed += std::min(16.0, dist / k / div + 0.25);
        while (owed >= 1.0) {
            owed -= 1.0;
            double u = randDouble(0, 1);
            QPointF at(last.x() + dx * u + randDouble(-9, 9) * k,
                       last.y() + dy * u + randDouble(8, 48) * k);
            switch (power) {
            case Power::Fire: flame(at, k, mainC, secondC); break;
            case Power::Ice:
                if (randDouble(0, 1) < 0.55) {
                    bits.push_back({at, {randDouble(-20, 20) * k, randDouble(-25, 15) * k}, 0, randDouble(0.6, 1.1),
                                    randDouble(3, 6.5) * k, -1.0, randDouble(0, 3), randDouble(-2, 2), Glow::Flake, mainC});
                } else {
                    bits.push_back({{at.x(), feet.y() + randDouble(-2, 5) * k}, {0, 0}, 0, 0.9,
                                    randDouble(4, 8) * k, -4.0, 0, 0, Glow::Smoke, hexRgba("EAF8FF", 0.55f)});
                }
                break;
            case Power::Quake:
                if (randDouble(0, 1) < 0.35) {
                    rock({at.x(), feet.y() + 3.0 * k}, k,
                         {randDouble(-60, 60) * k, randDouble(60, 150) * k},
                         feet.y() + randDouble(-6, 4) * k, secondC);
                } else {
                    bits.push_back({{at.x(), feet.y() + randDouble(0, 6) * k},
                                    {randDouble(-14, 14) * k, randDouble(5, 24) * k}, 0, 0.55,
                                    randDouble(4, 8) * k, 12.0, 0, 0, Glow::Smoke, hexRgba("CBB79C", 0.5f)});
                }
                break;
            case Power::Shadow: smoke(at, k, mainC, secondC); break;
            case Power::Stars:
                bits.push_back({at, {randDouble(-18, 18) * k, randDouble(-18, 18) * k}, 0, randDouble(0.5, 1.0),
                                randDouble(6, 13) * k, -7.0, randDouble(-0.4, 0.4), randDouble(-1, 1),
                                Glow::Star, randDouble(0, 1) < 0.65 ? mainC : secondC});
                break;
            default: break;
            }
        }
    }

    if (clock - strandAt > 0.045) {
        strandAt = clock;
        strands.resize(4);
        for (int i = 0; i < 4; ++i) {
            strands[i].resize(64);
            for (int j = 0; j < 64; ++j) strands[i][j] = randDouble(-1, 1);
        }
    }

    if (cue) {
        Act c = *cue;
        if (c == Act::LeftPaw || c == Act::RightPaw || c == Act::BothPaws) {
            burst(paw, k, mainC, secondC, c == Act::BothPaws ? 1.5 : 1.0, feet.y());
        } else if (c == Act::Meow || c == Act::Fall) {
            burst(body, k, mainC, secondC, 1.3, feet.y());
        }
    }

    if ((act == Act::Idle || act == Act::Sit) && clock > nextIdle) {
        nextIdle = clock + randDouble(0.35, 1.1);
        double side = randBool() ? 1.0 : -1.0;
        QPointF at(body.x() + side * randDouble(16, 34) * k, body.y() + randDouble(-18, 26) * k);
        switch (power) {
        case Power::Lightning:
            arc(at, {at.x() + side * randDouble(8, 20) * k, at.y() + randDouble(-20, 20) * k},
                1.0 * k, 0.16, randBool() ? mainC : secondC, k);
            break;
        case Power::Fire: flame(at, k * 0.7, mainC, secondC); break;
        case Power::Ice:
            bits.push_back({{at.x(), at.y() + 26.0 * k}, {randDouble(-6, 6) * k, -22.0 * k}, 0, 1.6,
                            4.0 * k, -1.5, 0, 1.0, Glow::Flake, mainC});
            break;
        case Power::Shadow: smoke({at.x(), feet.y() + 6.0 * k}, k * 0.8, mainC, secondC); break;
        case Power::Stars:
            bits.push_back({at, {0, 9.0 * k}, 0, 0.9, 9.0 * k, -5.0, 0, 0.8, Glow::Star, mainC});
            break;
        default: break;
        }
    }
}

void Powers::flame(QPointF p, double k, const V4& a, const V4& b) {
    bits.push_back({p, {randDouble(-14, 14) * k, randDouble(28, 85) * k}, 0, randDouble(0.3, 0.62),
                    randDouble(9, 17) * k, -20.0, 0, 0, Glow::Flame, randDouble(0, 1) < 0.6 ? a : b});
}

void Powers::smoke(QPointF p, double k, const V4& a, const V4& b) {
    V4 c = randDouble(0, 1) < 0.7 ? b : a;
    c.w = 0.55f;
    bits.push_back({p, {randDouble(-16, 16) * k, randDouble(2, 26) * k}, 0, randDouble(0.5, 0.95),
                    randDouble(9, 16) * k, 12.0, randDouble(0, 6), randDouble(-2, 2), Glow::Smoke, c});
}

void Powers::rock(QPointF p, double k, QPointF v, double floor, const V4& /*c*/) {
    bits.push_back({p, v, 0, randDouble(0.55, 0.9), randDouble(4, 8) * k, -1.0,
                    randDouble(0, 6), randDouble(-9, 9), Glow::Rock, hexRgba("8B7B6B"), 620.0, floor});
}

void Powers::arc(QPointF a, QPointF b, double w, double life, const V4& c, double k) {
    constexpr int n = 7;
    double dx = b.x() - a.x(), dy = b.y() - a.y(), l = std::max(std::hypot(dx, dy), 1.0);
    Arc ar; ar.life = life; ar.w = w; ar.color = c;
    ar.pts.reserve(n + 1);
    for (int i = 0; i <= n; ++i) {
        double u = double(i) / double(n);
        double j = (i == 0 || i == n) ? 0.0 : randDouble(-1, 1) * std::min(9.0 * k, l * 0.2);
        ar.pts.push_back({a.x() + dx * u - dy / l * j, a.y() + dy * u + dx / l * j});
    }
    arcs.push_back(std::move(ar));
}

void Powers::burst(QPointF p, double k, const V4& a, const V4& b, double big, double floor) {
    auto around = [](int n, auto fn) {
        double off = randDouble(0, 6);
        for (int i = 0; i < n; ++i) fn(off + double(i) / double(n) * TWO_PI + randDouble(-0.2, 0.2), i);
    };
    switch (kind) {
    case Power::Lightning:
        around(int(7 * big), [&](double g, int i) {
            double l = randDouble(26, 52) * k * big;
            arc(p, {p.x() + std::cos(g) * l, p.y() + std::sin(g) * l * 0.75},
                1.5 * k, randDouble(0.14, 0.3), i % 2 == 0 ? a : b, k);
        });
        bits.push_back({p, {0, 0}, 0, 0.22, 6.0 * k, 130.0 * big, 0, 0, Glow::Ring, a});
        break;
    case Power::Fire:
        around(int(16 * big), [&](double g, int) {
            flame(p, k, a, b);
            bits.last().v = {std::cos(g) * randDouble(50, 130) * k * big,
                             std::sin(g) * randDouble(30, 80) * k * big + 35.0 * k};
        });
        break;
    case Power::Ice:
        around(int(8 * big), [&](double g, int) {
            double l = randDouble(16, 30) * k * big;
            arcs.push_back({{p, {p.x() + std::cos(g) * l, p.y() + std::sin(g) * l * 0.7}}, 0, 0.4, 2.6 * k, a});
        });
        around(int(8 * big), [&](double g, int) {
            bits.push_back({p, {std::cos(g) * randDouble(40, 110) * k, std::sin(g) * randDouble(30, 80) * k + 20.0 * k},
                            0, 0.75, randDouble(4, 7) * k, -3.0, 0, randDouble(-4, 4), Glow::Flake, a});
        });
        break;
    case Power::Quake:
        for (int i = 0; i < 2; ++i) {
            bits.push_back({p, {0, 0}, 0, 0.42 + i * 0.14, (4.0 - i * 2.0) * k + 1.0,
                            (120.0 - i * 35.0) * big, 0, 0, Glow::Ring, i == 0 ? a : b});
        }
        around(int(9 * big), [&](double g, int) {
            rock(p, k, {std::cos(g) * randDouble(50, 130) * k, randDouble(110, 230) * k * big},
                 floor + randDouble(-10, 4) * k, b);
        });
        break;
    case Power::Shadow:
        around(int(12 * big), [&](double g, int) {
            smoke(p, k, a, b);
            bits.last().v = {std::cos(g) * randDouble(40, 100) * k * big,
                             std::sin(g) * randDouble(25, 60) * k * big};
        });
        break;
    case Power::Stars:
        around(int(12 * big), [&](double g, int i) {
            bits.push_back({p, {std::cos(g) * randDouble(60, 150) * k * big,
                                std::sin(g) * randDouble(50, 110) * k * big},
                            0, randDouble(0.45, 0.8), randDouble(8, 15) * k, -9.0,
                            randDouble(-0.5, 0.5), randDouble(-2, 2), Glow::Star, i % 3 == 0 ? b : a});
        });
        break;
    case Power::None: break;
    }
}

QVector<Spark> Powers::sparks(const Style& s, double k) const {
    QVector<Spark> out, cores;
    V4 mainC = hexRgba(s.accent), secondC = hexRgba(s.accessoryColor);
    auto seg = [&](QPointF a, QPointF b, double ra, double rb, V4 c, Glow g, double turn = 0.0) {
        Spark sp{V4(float(a.x()), float(a.y()), float(b.x()), float(b.y())),
                 c, V4(float(ra), float(rb), float(int(g)), float(turn))};
        out.push_back(sp);
        if (g == Glow::Bolt) {
            sp.shape.z = float(int(Glow::Core));
            cores.push_back(sp);
        }
    };

    if (kind == Power::Lightning && trail.size() > 2 && strands.size() == 4) {
        struct PathPt { QPointF p; double age; };
        QVector<PathPt> path;
        double carry = 0.0, gap = 13.0 * k;
        for (int i = trail.size() - 1; i > 0; --i) {
            if (!trail[i].on) continue;
            QPointF a = trail[i].p, b = trail[i - 1].p;
            double l = std::hypot(b.x() - a.x(), b.y() - a.y());
            if (l <= 0.01 || l >= 900.0) continue;
            while (carry <= l && path.size() < 62) {
                double u = carry / l;
                path.push_back({{a.x() + (b.x() - a.x()) * u, a.y() + (b.y() - a.y()) * u}, clock - trail[i].t});
                carry += gap;
            }
            carry -= l;
        }
        if (path.size() > 1) {
            const double highs[4] = {50.0, 34.0, 20.0, 8.0};
            for (int n = 0; n < 4; ++n) {
                auto at = [&](int i) -> QPointF {
                    double j = strands[n][i], outF = std::min(1.0, double(i) / 3.0);
                    return {path[i].p.x() + strands[(n + 1) % 4][i] * 6.0 * k * outF,
                            path[i].p.y() + (highs[n] + j * 11.0 * outF) * k};
                };
                for (int i = 0; i < path.size() - 1; ++i) {
                    double f = std::max(0.0, 1.0 - path[i].age / 0.34);
                    double g = std::max(0.0, 1.0 - path[i + 1].age / 0.34);
                    if (f <= 0.02) break;
                    V4 c = (n % 2 == 0) ? mainC : secondC;
                    c.w = float(std::min(1.0, f * 1.6));
                    double w = (n == 1) ? 3.0 : 2.0;
                    seg(at(i), at(i + 1), w * k * f, w * k * g, c, Glow::Bolt);
                    if (i > 1 && std::abs(strands[(n + 2) % 4][i]) > 0.86) {
                        QPointF q = at(i);
                        seg(q, {q.x() + strands[n][i + 1] * 18.0 * k, q.y() + strands[(n + 3) % 4][i] * 20.0 * k},
                            1.1 * k * f, 0.3 * k, c, Glow::Bolt);
                    }
                }
            }
        }
    }

    for (const auto& b : bits) {
        double u = b.age / b.life;
        V4 c = b.color;
        c.w *= float(std::min(1.0, (1.0 - u) * (b.kind == Glow::Smoke ? 1.2 : 2.2)));
        seg(b.p, b.p, b.r, b.r, c, b.kind, b.turn);
    }
    for (const auto& a : arcs) {
        double f = 1.0 - a.age / a.life;
        V4 c = a.color;
        c.w = float(std::min(1.0, f * 1.8));
        int segs = a.pts.size() - 1;
        for (int i = 0; i < segs; ++i) {
            seg(a.pts[i], a.pts[i + 1],
                a.w * (1.0 - double(i) / double(segs) * 0.8),
                a.w * (1.0 - double(i + 1) / double(segs) * 0.8),
                c, Glow::Bolt);
        }
    }

    out.append(cores);
    return out;
}

} // namespace cat
