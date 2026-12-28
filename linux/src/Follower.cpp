#include "Follower.hpp"
#include "Rig.hpp"

namespace cat {

void Follower::jump(QPointF p) {
    pos = p;
    last = p;
}

void Follower::step(double dt, const MouseSample& m) {
    clock += dt;
    cooldown -= dt;
    cue.reset();
    QPointF from = last.value_or(m.p);
    last = m.p;
    double dx = m.p.x() - from.x();
    double moved = std::hypot(dx, m.p.y() - from.y());
    double wasIdle = idle;
    if (moved > 0.5 || m.leftClicks + m.rightClicks + m.otherClicks > 0 || m.scroll != 0.0) {
        idle = 0.0;
    } else {
        idle += dt;
    }
    if (idle < wasIdle) nextStretch = randDouble(12.0, 17.0);
    if (idle == 0.0 || m.typed) {
        if (calm > 0.0) {
            playFrom = randDouble(11.0, 14.0);
            playFor = randDouble(14.0, 20.0);
        }
        calm = 0.0;
    } else {
        calm += dt;
    }
    shrink += ((m.small ? 0.62 : 1.0) - shrink) * (1.0 - std::exp(-12.0 * dt));
    double k = size * shrink;
    Act act = anim.act;

    // Shake detection
    if (dx != 0.0) {
        if (dx * dirX < 0.0) {
            if (std::abs(runX) > 14.0 && clock - runStart < 0.6) {
                reversals.push_back({clock, std::abs(runX) / std::max(0.01, clock - runStart)});
            }
            runX = 0.0;
            runStart = clock;
        }
        if (runX == 0.0) runStart = clock - dt;
        runX += dx;
        dirX = dx;
    }
    reversals.erase(std::remove_if(reversals.begin(), reversals.end(),
                                   [&](const Reversal& r) { return clock - r.at > 1.3; }),
                    reversals.end());
    std::optional<Act> shake;
    if (reversals.size() >= 5 && cooldown <= 0.0 && !m.left) {
        double sum = 0.0;
        for (const auto& r : reversals) sum += r.speed;
        double v = sum / double(reversals.size());
        shake = (v > 1100.0) ? Act::Fall : Act::Purr;
        reversals.clear();
        cooldown = 3.0;
    }

    // Where to look and stand
    constexpr float reach = 33.f;
    auto pawPos = [&](float h) -> QPointF {
        V2 g = projectGround(std::cos(h) * reach, std::sin(h) * reach);
        return {double(g.x) * k, double(g.y) * k - 1.0};
    };
    QPointF to(m.p.x() - pos.x(), m.p.y() - pos.y());
    double dist = std::hypot(to.x(), to.y());
    QPointF tailP = trail.value_or(m.p);
    QPointF pull(m.p.x() - tailP.x(), m.p.y() - tailP.y());
    double leash = std::hypot(pull.x(), pull.y());
    double reachLeash = 12.0 * k;
    trail = tailP;
    if (leash > reachLeash) {
        trail = QPointF(m.p.x() - pull.x() / leash * reachLeash, m.p.y() - pull.y() / leash * reachLeash);
        wanted = std::atan2(float(pull.y()) / 0.62f, float(pull.x()));
    } else if (idle > 0.35 && !m.left && act != Act::Fall && act != Act::Purr) {
        wanted = std::cos(wanted) <= 0.f ? -2.35f : -0.8f;
    }

    bool locked = (act == Act::Fall || act == Act::Purr) && !anim.finished();
    if (!locked) {
        float turn = wrapAngle(wanted - anim.heading);
        if (std::abs(turn) > 2.2f && std::sin(wanted) < 0.4f && std::sin(anim.heading + turn * 0.5f) > 0.1f) {
            turn -= (turn > 0.f) ? TWO_PI : -TWO_PI;
        }
        float maxTurn = float(dt) * 15.f;
        float nowTurn = std::clamp(turn * float(1.0 - std::exp(-18.0 * dt)), -maxTurn, maxTurn);
        anim.heading = wrapAngle(anim.heading + nowTurn);
        anim.turnRate += (nowTurn / float(dt) - anim.turnRate) * float(1.0 - std::exp(-20.0 * dt));
    } else {
        anim.turnRate = 0.f;
    }

    QPointF q = pawPos(anim.heading);
    QPointF goal(m.p.x() - q.x(), m.p.y() - q.y());
    double ex = goal.x() - pos.x(), ey = goal.y() - pos.y();
    double err = std::hypot(ex, ey);
    gap = dist;
    double speed = 0.0;
    double pullIn = locked ? std::max(0.0, 1.0 - 90.0 / std::max(err, 1.0)) : 1.0;
    if (pullIn > 0.0) {
        double f = (1.0 - std::exp(-(m.left ? 22.0 : 11.0) * dt)) * pullIn;
        pos.rx() += ex * f;
        pos.ry() += ey * f;
        speed = err * f / dt;
    }
    double unit = speed / k;
    double pushD = (unit - velocity) * (1.0 - std::exp(-9.0 * dt));
    velocity += pushD;
    anim.push = std::clamp(float(pushD / dt) / 2200.f, -1.f, 1.f);

    // Pick move
    anim.held = m.left || m.right || m.other;
    if (m.leftClicks > 0) downAt = m.p;
    if (!m.left) {
        downAt.reset();
        dragging = false;
    } else if (downAt && std::hypot(m.p.x() - downAt->x(), m.p.y() - downAt->y()) > 6.0) {
        dragging = true;
    }
    scrollIdle = (m.scroll != 0.0) ? 0.0 : (scrollIdle + dt);
    bool moving = (unit > 26.0 || err > 9.0 * k);

    if (shake) {
        if (*shake == Act::Fall) {
            anim.heading = std::cos(anim.heading) <= 0.f ? -2.75f : -0.4f;
            wanted = anim.heading;
        }
        anim.play(*shake, true);
        cue = *shake;
    } else if (m.leftClicks > 0) {
        anim.play(Act::LeftPaw, true); cue = Act::LeftPaw;
    } else if (m.rightClicks > 0) {
        anim.play(Act::RightPaw, true); cue = Act::RightPaw;
    } else if (m.otherClicks > 0) {
        anim.play(Act::BothPaws, true); cue = Act::BothPaws;
    } else if (dragging) {
        anim.play(Act::Drag);
    } else if (m.volume.has_value()) {
        anim.loudness = *m.volume;
        bool again = (act == Act::Meow);
        anim.play(Act::Meow, true); cue = Act::Meow;
        if (again) anim.step(0.13f);
    } else if (actDuration(act).has_value() && !anim.finished() &&
               !(moving && (act == Act::Stretch || act == Act::Wake) && dist > 70.0 * k)) {
        // let timed act finish
    } else if (scrollIdle < 0.32 && (std::abs(m.scroll) > 0.0 || act == Act::Roll)) {
        if (act != Act::Roll) cue = Act::Roll;
        anim.play(Act::Roll);
    } else if (moving) {
        if (act == Act::Sleep && anim.t > 3.f && dist < 90.0 * k) anim.play(Act::Wake);
        else anim.play(unit > (act == Act::Run ? 190.0 : 260.0) ? Act::Run : Act::Walk);
    } else if (m.busy) {
        anim.play(Act::Loading);
    } else if (act == Act::Sleep && idle < 0.1) {
        anim.play(Act::Wake);
    } else if (idle > (toy == Plaything::None ? 40.0 : 80.0) && allowSleep) {
        anim.play(Act::Sleep);
    } else if (toy != Plaything::None && calm > playFrom) {
        anim.toys = toy;
        if (calm < playFrom + playFor) {
            anim.play(Act::Play);
        } else {
            playFrom = calm + randDouble(8.0, 14.0);
            playFor = randDouble(14.0, 20.0);
            anim.play(Act::Sit);
        }
    } else if (idle > 6.0) {
        if (idle > nextStretch) {
            nextStretch = idle + randDouble(14.0, 24.0);
            anim.play(Act::Stretch, true);
        } else {
            anim.play(Act::Sit);
        }
    } else {
        anim.play(Act::Idle);
    }

    anim.gait = (anim.act == Act::Run)
                    ? float(std::clamp(unit / 120.0, 2.0, 3.4))
                    : float(std::clamp(unit / 55.0, 1.1, 2.6));
    if (m.scroll != 0.0) {
        anim.rollSpeed = float(std::clamp(std::abs(m.scroll) * 1.1 + 4.0, 4.0, 16.0)) * (m.scroll > 0.0 ? -1.f : 1.f);
    }
    anim.step(float(dt));
}

} // namespace cat
