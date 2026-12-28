#include "Rig.hpp"

namespace cat {

RigFrame buildRig(const Pose& pose, const Style& s, float heading,
                  EyeMode eyes, float spinner, float time,
                  float shadow, float wind) {
    RigFrame out;
    out.prims.reserve(64);
    float ch = std::cos(heading), sh = std::sin(heading);
    float cx = std::cos(pose.rollX), sx = std::sin(pose.rollX);
    float cy = std::cos(pose.rollY), sy = std::sin(pose.rollY);
    constexpr float pivot = 23.f;
    bool rolling = std::abs(pose.rollX) > 0.01f || std::abs(pose.rollY) > 0.01f;

    auto rot = [&](V3 v) -> V3 {
        if (!rolling) return v;
        V3 a{v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy};
        return {a.x, a.y * cx - a.z * sx, a.y * sx + a.z * cx};
    };
    auto world = [&](V3 p) -> V3 {
        V3 q = p;
        q.z -= pivot;
        q = rot(q);
        q.z += pivot;
        q.x *= 1.f - pose.squash * 0.5f;
        q.y *= 1.f - pose.squash * 0.5f;
        q.z = q.z * (1.f + pose.squash) + pose.lift;
        return {q.x * ch - q.y * sh, q.x * sh + q.y * ch, q.z};
    };
    auto viewDir = [&](V3 d) -> V3 {
        V3 q = rot(d);
        V3 w{q.x * ch - q.y * sh, q.x * sh + q.y * ch, q.z};
        return {w.x, w.y * CAM_S + w.z * CAM_C, -w.y * CAM_C + w.z * CAM_S};
    };
    auto proj = [&](V3 w) -> V3 {
        return {w.x + ORIGIN_U.x, w.y * CAM_S + w.z * CAM_C + ORIGIN_U.y, -w.y * CAM_C + w.z * CAM_S};
    };
    auto ground = [&](V3 w) -> V2 {
        return {w.x + w.z * 0.24f + ORIGIN_U.x, (w.y - w.z * 0.02f) * CAM_S + ORIGIN_U.y - 1.f};
    };
    auto flat = [&](V3 p) -> V2 {
        V3 q = proj(world(p));
        return {q.x, q.y};
    };
    auto add = [&](V3 a, float ra, V3 b, float rb, Part part, float k,
                   V3 up = {0.f, 0.f, 1.f}, float t0 = 0.f, float t1 = 1.f, float side = 0.f) {
        if (out.prims.size() >= MAX_PRIMS) return;
        V3 wa = world(a), wb = world(b);
        V3 pa = proj(wa), pb = proj(wb);
        V2 ga = ground(wa), gb = ground(wb);
        V3 u = viewDir(up);
        out.prims.push_back(Prim{
            V4(pa, ra), V4(pb, rb), V4(ga.x, ga.y, gb.x, gb.y),
            V4(u, k), V4(float(int(part)), t0, t1, side)
        });
    };

    // Bipedal chibi mascot remapping for Sprout (analytic 4-leaf clover head, organic white face, shield+padlock chest, 4-leaf clover tail)
    if (s.animal == Animal::Sprout) {
        float sitAmt = clamp01((30.f - pose.hip.z) / 14.f);
        float sleepAmt = clamp01((24.f - pose.chest.z) / 10.f);
        float bowAmt = clamp01((30.f - pose.chest.z) / 12.f) * (1.f - sleepAmt) * (1.f - pose.tuck);
        float stand = (1.f - sleepAmt) * (1.f - pose.tuck);

        // True chibi mascot proportions measured from reference: head ~69% of total height, body+legs ~31%
        V3 hipS{-0.5f, pose.hip.y * 0.40f, mix(22.5f, 16.0f, sitAmt) + (pose.hip.z - 33.f) * 0.24f * (1.f - sitAmt)};
        V3 chestS{0.2f + bowAmt * 4.5f + (pose.chest.x - 11.f) * 0.24f, pose.chest.y * 0.40f,
                  mix(34.5f, 26.5f, sitAmt) - bowAmt * 2.5f + (pose.chest.z - 34.f) * 0.24f * (1.f - sitAmt)};
        V3 headS{1.2f + bowAmt * 5.5f + (pose.head.x - 23.f) * 0.22f, pose.head.y * 0.46f,
                 mix(77.0f, 67.0f, sitAmt) - bowAmt * 4.5f + (pose.head.z - 58.f) * 0.24f * (1.f - sitAmt)};

        // Blend cleanly into cozy loaf when sleeping or clover ball when rolling
        V3 hipP = mix(mix(hipS, V3{-8.f, 0.f, 13.f}, sleepAmt), V3{-4.f, 0.f, 20.f}, pose.tuck);
        V3 chestP = mix(mix(chestS, V3{4.f, 0.f, 16.f}, sleepAmt), V3{4.f, 0.f, 25.f}, pose.tuck);
        V3 headP = mix(mix(headS, V3{12.f, 2.f, 39.f}, sleepAmt), V3{5.f, 0.f, 40.f}, pose.tuck);

        // Compact straight-sided plush onesie torso: pr[0] = hip bar, pr[1] = chest bar (shader derives torso basis tL, tU, tF from pr[0..1]).
        // pr[2..3] = left & right vertical side pillars connecting hip to chest flush with the legs -> 100% ruler-straight vertical torso+leg walls!
        float tw = 7.4f * s.chub;
        float tr = 9.2f * s.chub;
        V3 tAxis = normalize(chestP - hipP + V3{0.f, 0.f, 0.001f});
        V3 dorsal = normalize(V3{-tAxis.z, 0.f, tAxis.x} + V3{0.001f, 0.f, 0.001f});
        add(hipP + V3{0.f, -tw, 0.f}, tr, hipP + V3{0.f, tw, 0.f}, tr, Part::Body, 0.f, dorsal, 0.f, 0.5f);
        add(chestP + V3{0.f, -tw, 0.f}, tr, chestP + V3{0.f, tw, 0.f}, tr, Part::Body, 0.f, dorsal, 0.5f, 1.f);
        add(hipP + V3{0.f, -tw, 0.f}, tr, chestP + V3{0.f, -tw, 0.f}, tr, Part::Body, 0.f, dorsal, 0.f, 1.f);
        add(hipP + V3{0.f, tw, 0.f}, tr, chestP + V3{0.f, tw, 0.f}, tr, Part::Body, 0.f, dorsal, 0.f, 1.f);

        // Head frame
        float cyaw = std::cos(pose.headYaw), syaw = std::sin(pose.headYaw);
        float cp = std::cos(pose.headPitch * 0.55f), sp = std::sin(pose.headPitch * 0.55f);
        float cr2 = std::cos(pose.headRoll), sr = std::sin(pose.headRoll);
        V3 F{cyaw * cp, syaw * cp, sp};
        V3 L0{-syaw, cyaw, 0.f};
        V3 U0 = cross(F, L0);
        V3 L = L0 * cr2 + U0 * sr;
        V3 U = U0 * cr2 - L0 * sr;
        float hs = s.head;
        float maneS = 0.78f + 0.22f * s.ears * (1.f - pose.tuck * 0.18f);
        auto H = [&](float f, float l, float u) -> V3 { return headP + (F * f + L * l + U * u) * hs; };

        // Single clean analytic 4-leaf clover head anchor (shader renders exact C-infinity clover mane + organic baby-cheek white face!)
        // a.w carries the clover radius scale (maneS * hs); b.w carries shadow radius.
        add(H(2.0f, 0.f, 0.f), 32.0f * hs * maneS, H(2.0f, 0.f, 0.1f), 32.0f * hs * maneS, Part::Head, 0.f, U, maneS, hs, 0.f);

        // Two stubby vertical bipedal legs continuing seamlessly down from the torso walls, with flat horizontal white shoes
        auto bLeg = [&](V3 origFoot, float side) {
            V3 d = origFoot - V3{-20.f, side * 7.5f, 5.f};
            float legR = 6.5f * (0.85f + 0.15f * s.chub);
            float legY = side * (tw + tr - legR);
            V3 standFoot{0.0f + d.x * 0.45f, legY, legR + std::max(0.f, d.z) * 0.95f};
            V3 sitFoot{9.5f, legY, legR + 0.5f};
            V3 sleepFoot{-6.f, side * 9.5f, legR};
            V3 rollFoot{2.f, side * 7.f, 9.f};
            V3 foot = mix(mix(mix(standFoot, sitFoot, sitAmt), sleepFoot, sleepAmt), rollFoot, pose.tuck);
            V3 root = hipP + V3{0.f, legY, -0.5f};
            V3 knee = mix(root, foot, 0.36f) + V3{0.20f * (1.f - sleepAmt), 0.f, 0.f};
            V3 toe = foot + V3{0.10f, 0.f, 0.f};
            add(root, legR, knee, legR, Part::Hindleg, 0.0f, {0, 0, 1}, 0.f, 0.5f);
            add(knee, legR, foot, legR, Part::Hindlow, 0.0f, {0, 0, 1}, 0.5f, 1.f);
            add(foot, legR, toe, legR * 0.98f, Part::Paw, 0.0f, {0, 0, 1}, 0.f, 1.f, 0.f);
            out.bones.push_back({flat(root), flat(knee), flat(foot), flat(toe)});
        };
        bLeg(pose.hl, 1.f);
        bLeg(pose.hr, -1.f);

        // Two smooth chubby sleeves curving smoothly along torso sides with crisp white mittens (no elbow kink)
        auto bArm = [&](V3 origPaw, float side) {
            V3 d = origPaw - V3{13.f, side * 7.f, 5.f};
            float reach = clamp01((d.x - 6.f) / 14.f);
            float shY = side * (tw + tr - 0.5f);
            V3 standHand{
                0.8f + d.x * 0.85f,
                side * (tw + tr + 2.8f - reach * 8.5f) + d.y * 0.25f,
                21.8f + d.z * 0.85f + std::max(0.f, d.x) * 0.28f
            };
            V3 sitHand{8.5f, side * (tw + tr + 2.2f), 19.0f};
            V3 sleepHand{11.f, side * 8.f, 7.f};
            V3 rollHand{9.f, side * 6.f, 14.f};
            V3 hand = mix(mix(mix(standHand, sitHand, sitAmt * (1.f - reach)), sleepHand, sleepAmt), rollHand, pose.tuck);
            V3 shoulder = chestP + V3{0.4f, shY, 0.8f};
            V3 elbow = mix(shoulder, hand, 0.50f) + V3{-0.1f, side * 0.35f, 0.3f};
            V3 tip = hand + normalize(hand - elbow + V3{0.f, 0.f, -0.001f}) * 0.4f;
            add(shoulder, 5.0f, elbow, 4.8f, Part::Foreleg, 1.4f, {0, 0, 1}, 0.f, 0.5f, side);
            add(elbow, 4.8f, hand, 4.6f, Part::Forelow, 0.0f, {0, 0, 1}, 0.5f, 1.f, side);
            add(hand, 4.6f, tip, 4.5f, Part::Paw, 0.0f, {0, 0, 1}, 0.f, 1.f, side);
            out.bones.push_back({flat(shoulder), flat(elbow), flat(hand), flat(tip)});
        };
        bArm(pose.fl, 1.f);
        bArm(pose.fr, -1.f);

        // Silky-smooth constant-width curved green tail stem emerging cleanly from behind the unbroken right leg outline + 4-leaf clover tip!
        V3 tp = hipP + V3{-4.2f, (tw + tr - 1.5f) * stand, -9.8f * stand};
        float el = mix(-0.14f, pose.tailUp * 0.20f, 0.20f);
        float sd = 1.55f * stand + pose.tailSide * 0.35f;
        QVector<V2> tailBones = {flat(hipP), flat(tp)};
        constexpr int tn = 12;
        float tSeg = 17.5f * s.tail * (1.f - pose.tuck * 0.5f) / float(tn);
        for (int i = 0; i < tn; ++i) {
            V3 dir{-std::cos(el) * std::cos(sd), std::cos(el) * std::sin(sd), std::sin(el)};
            V3 q = tp + dir * tSeg;
            if (!rolling) q.z = std::max(q.z, 5.5f);
            float t0 = float(i) / float(tn), t1 = float(i + 1) / float(tn);
            add(tp, mix(2.75f, 2.50f, t0), q, mix(2.75f, 2.50f, t1), Part::Tail, 0.0f, {-1.f, 0.f, 0.f}, t0, t1, 0.f);
            tp = q;
            tailBones.push_back(flat(q));
            float u = float(i) / float(tn - 1);
            el += (0.105f + pose.tailCurl * 0.14f) * (0.45f + 1.05f * u);
            sd += (-0.015f * stand + pose.tailSideCurl * 0.14f + pose.tailWave * std::sin(time * 3.2f - u * 3.0f)) * 0.18f;
        }
        // Single analytic true 4-leaf clover (🍀) anchor at tail tip
        float tuftS = 0.86f + 0.14f * s.fluff;
        V3 tuftC = tp + V3{0.8f, 3.8f * stand, 2.5f};
        add(tuftC, 8.4f * tuftS, tuftC + V3{0.2f, 0.f, 0.1f}, 8.4f * tuftS, Part::Tail, 0.f, {-1, 0, 0}, 0.9f, 1.f, 2.f);

        // Accessories adjusted for chibi proportions
        switch (s.accessory) {
        case Accessory::None: break;
        case Accessory::Collar:
        case Accessory::Bow: {
            V3 n = chestP + V3{2.f, 0.f, 4.5f};
            float r = 11.5f * std::max(s.chub, hs);
            V3 prev = n + V3{r * 0.72f, 0.f, 0.f};
            for (int i = 1; i <= 10; ++i) {
                float a = float(i) / 10.f * TWO_PI;
                V3 q = n + V3{std::cos(a) * r * 0.72f, std::sin(a) * r, 0.f};
                add(prev, 2.2f, q, 2.2f, Part::Acc, 0.f); prev = q;
            }
            V3 c = n + V3{r * 0.85f, 0.f, -0.5f};
            if (s.accessory == Accessory::Collar) add(c, 3.6f, c + V3{0.5f, 0.f, -0.5f}, 3.6f, Part::White, 0.f);
            else {
                for (float y : {1.f, -1.f}) add(c + V3{0.f, y, 0.f}, 1.5f, c + V3{0.5f, y * 7.5f, 0.f}, 4.4f, Part::Acc, 0.f);
                add(c + V3{1.5f, 0.f, 0.f}, 2.2f, c + V3{1.5f, 0.f, 0.1f}, 2.2f, Part::White, 0.f);
            }
            break;
        }
        case Accessory::Cape: {
            for (float y : {0.f, -1.f, 1.f}) {
                float flap = std::sin(time * (4.f + 13.f * wind) + y * 1.3f) * (0.6f + 4.4f * wind);
                V3 a = chestP + V3{-7.f, y * 8.f, 3.f};
                V3 b = mix(chestP, hipP, 0.55f) + V3{-13.f - 5.f * wind, y * 11.f, flap * 0.4f};
                V3 c = hipP + V3{-16.f - 14.f * wind, y * 14.f, -2.f + flap};
                V3 d = c + mix(V3{-4.f, y * 2.f, -9.f}, V3{-15.f, y * 3.f, 2.f - flap * 1.5f}, wind);
                if (!rolling) { c.z = std::max(c.z, 7.f); d.z = std::max(d.z, 5.f); }
                add(a, 4.8f, b, 5.2f, Part::Acc, 3.f); add(b, 5.2f, c, 5.6f, Part::Acc, 3.f); add(c, 5.6f, d, 4.8f, Part::Acc, 3.f);
            }
            break;
        }
        case Accessory::Santa: {
            float tilt = std::sin(time * 2.f) * 2.f;
            V3 prev = H(2.f, 14.f, 40.f);
            for (int i = 1; i <= 10; ++i) {
                float a = float(i) / 10.f * TWO_PI;
                V3 q = H(2.f + 10.f * -std::sin(a), 14.f * std::cos(a), 40.f);
                add(prev, 3.8f, q, 3.8f, Part::White, 0.f); prev = q;
            }
            add(H(2.f, 0.f, 42.f), 11.5f, H(-3.f, 4.f, 57.f), 5.5f, Part::Acc, 0.f);
            add(H(-3.f, 4.f, 57.f), 5.5f, H(-10.f, 14.f + tilt, 58.f), 2.6f, Part::Acc, 1.f);
            add(H(-11.f, 18.f + tilt, 54.f), 4.8f, H(-11.f, 18.f + tilt, 54.1f), 4.8f, Part::White, 0.f);
            break;
        }
        }

        // Uniforms & anchors (headC = clover head center in view space, headC.w = 22 * hs)
        V3 hc = proj(world(H(2.0f, 0.f, 0.f)));
        V4 furC = hexRgba(s.fur);
        out.u.headC = V4(hc, 22.0f * hs);
        out.u.headF = V4(viewDir(F), 0.f);
        out.u.headL = V4(viewDir(L), 0.f);
        out.u.headU = V4(viewDir(U), 0.f);
        out.u.fur = furC;
        out.u.fur2 = hexRgba(s.fur2);
        out.u.eye = hexRgba(s.eye);
        out.u.pupil = hexRgba(s.pupil);
        out.u.outline = hexRgba(s.outline);
        out.u.inner = hexRgba(s.inner);
        out.u.acc = hexRgba(s.accessoryColor);
        out.u.line = hexRgba(s.inner);
        out.u.p1 = V4(float(int(s.pattern)), 3.2f * s.outlineWidth, float(int(eyes)), pose.eyeOpen);
        out.u.p2 = V4(pose.mouth, spinner, s.nose ? 1.f : 0.f, s.eyeSize);
        out.u.p3 = V4(0.17f * shadow, s.pupilSize, float(int(s.animal)), maneS);
        out.u.view.z = float(out.prims.size());
        out.u.view.w = time;

        out.head = {hc.x, hc.y};
        V2 e1 = flat(H(0.f, 14.f, 44.f)), e2 = flat(H(0.f, -14.f, 44.f));
        out.earTop = {hc.x, std::max(e1.y, e2.y)};
        float lead = clamp01((pose.fr.x - pose.fl.x) / 12.f + 0.5f);
        out.paw = flat(mix(V3{16.f, 14.f, 20.f}, V3{16.f, -14.f, 20.f}, lead) * stand + V3{12.f, 0.f, 8.f} * (1.f - stand));

        out.bones.push_back(tailBones);
        out.bones.push_back({flat(hipP), flat(chestP), flat(headP)});
        return out;
    }

    // Torso
    V3 axis = normalize(pose.chest - pose.hip);
    V3 dorsal = normalize(V3{-axis.z, 0.f, axis.x} + V3{0.f, 0.f, 0.001f});
    float hr = pose.hipR * s.chub, cr = pose.chestR * s.chub;
    add(pose.hip, hr, pose.chest, cr, Part::Body, 0.f, dorsal);

    // Head frame
    float cyaw = std::cos(pose.headYaw), syaw = std::sin(pose.headYaw);
    float cp = std::cos(pose.headPitch), sp = std::sin(pose.headPitch);
    float cr2 = std::cos(pose.headRoll), sr = std::sin(pose.headRoll);
    V3 F{cyaw * cp, syaw * cp, sp};
    V3 L0{-syaw, cyaw, 0.f};
    V3 U0 = cross(F, L0);
    V3 L = L0 * cr2 + U0 * sr;
    V3 U = U0 * cr2 - L0 * sr;
    float hs = s.head * 1.1f;
    auto H = [&](float f, float l, float u) -> V3 { return pose.head + (F * f + L * l + U * u) * hs; };
    V3 neckEnd = mix(pose.chest, pose.head, 0.6f);
    add(pose.chest, cr * 0.92f, neckEnd, 13.f * hs, Part::Neck, 9.f, dorsal);
    float R = 19.f * hs;
    add(H(-1.5f, 0.f, 2.f), 18.f * hs, H(3.f, 0.f, -3.f), 16.f * hs, Part::Head, 8.f, U);
    if (s.animal == Animal::Fox || s.animal == Animal::Dog) {
        add(H(8.f, 0.f, -6.f), 10.f * hs,
            H(s.animal == Animal::Fox ? 23.f : 19.f, 0.f, -7.f),
            (s.animal == Animal::Fox ? 3.2f : 7.f) * hs, Part::Muzzle, 5.f, U);
    }
    if (s.animal == Animal::Bear) {
        add(H(8.f, 0.f, -6.f), 9.f * hs, H(15.f, 0.f, -6.f), 7.f * hs, Part::Muzzle, 3.f, U);
    }

    // Ears
    float e = s.ears, back = pose.earBack;
    for (float side : {1.f, -1.f}) {
        switch (s.animal) {
        case Animal::Bunny: {
            float flop = 0.12f + back * 0.7f;
            V3 mid = H(-3.f - 18.f * flop, side * 9.f, 12.f + 22.f * e);
            V3 tip = H(-4.f - 46.f * flop, side * (11.f + 6.f * flop), 10.f + 46.f * e * (1.f - flop * 0.5f));
            add(H(-1.f, side * 7.f, 11.f), 6.f, mid, 7.2f, Part::Ear, 5.f, F, 0.f, 0.5f, side);
            add(mid, 7.2f, tip, 3.6f, Part::Ear, 3.f, F, 0.5f, 1.f, side);
            break;
        }
        case Animal::Bear:
            add(H(-2.f, side * 12.f, 12.f), 7.f * e, H(-3.f - 4.f * back, side * 14.f, 17.f), 7.f * e, Part::Ear, 2.f, F, 0.f, 1.f, side);
            break;
        case Animal::Dog:
            add(H(-2.f, side * 13.f, 12.f), 6.f, H(-3.f - 6.f * back, side * 20.f, 6.f), 7.5f * e, Part::Ear, 3.f, F, 0.f, 0.5f, side);
            add(H(-3.f - 6.f * back, side * 20.f, 6.f), 7.5f * e, H(-2.f - 12.f * back, side * 21.f, 6.f - 15.f * e), 6.f * e, Part::Ear, 2.f, F, 0.5f, 1.f, side);
            break;
        default: {
            float tall = (24.f - 6.f * back) * e * (1.f - pose.tuck * 0.55f);
            V3 mid = H(-2.5f - 4.f * back, side * (11.f + 2.f * back), 9.f + tall * 0.5f);
            V3 tip = H(-4.f - 11.f * back, side * (13.f + 6.f * back), 9.f + tall);
            add(H(-2.f, side * 9.f, 7.f), 10.5f, mid, 6.9f, Part::Ear, 6.f, F, 0.f, 0.5f, side);
            add(mid, 6.9f, tip, 1.5f + pose.tuck * 3.f, Part::Ear, 5.f, F, 0.5f, 1.f, side);
            break;
        }
        }
    }

    // Legs
    auto leg = [&](V3 root, V3 paw, bool front) {
        float bend = front ? -2.f : 4.f;
        V3 knee = mix(root, paw, 0.52f) + V3{bend, 0.f, 0.f};
        V3 footP = paw + V3{3.2f, 0.f, 0.f};
        add(root, front ? 8.f : 9.4f, knee, 6.7f, front ? Part::Foreleg : Part::Hindleg, 6.f, {0, 0, 1}, 0.f, 0.5f);
        add(knee, 6.7f, paw, 6.f, front ? Part::Forelow : Part::Hindlow, 4.f, {0, 0, 1}, 0.5f, 1.f);
        add(paw, 6.2f, footP, 6.f, Part::Paw, 2.f);
        out.bones.push_back({flat(root), flat(knee), flat(paw), flat(footP)});
    };
    leg(pose.chest + V3{0.f, 6.f, -3.f}, pose.fl, true);
    leg(pose.chest + V3{0.f, -6.f, -3.f}, pose.fr, true);
    leg(pose.hip + V3{-1.f, 7.f, -3.f}, pose.hl, false);
    leg(pose.hip + V3{-1.f, -7.f, -3.f}, pose.hr, false);

    // Tail
    V3 tp = pose.hip + pose.tailBase;
    float el = pose.tailUp, sd = pose.tailSide;
    QVector<V2> tailBones = {flat(pose.hip), flat(tp)};
    bool shortTail = (s.animal == Animal::Bunny || s.animal == Animal::Bear);
    if (shortTail) {
        V3 n = pose.hip + V3{-hr * 0.95f, 0.f, 4.f};
        add(n, 7.f * s.tail, n + V3{-1.f, 0.f, 1.f}, 7.f * s.tail,
            s.animal == Animal::Bunny ? Part::White : Part::Tail, 1.f);
    } else {
        constexpr int n = 18;
        float seg = 60.f * s.tail * (1.f - pose.tuck * 0.55f) / float(n);
        auto rad = [&](float t) -> float {
            float thin = 5.2f - 2.2f * t;
            return thin + (s.fluff - 1.f) * 4.2f * std::sin(PI * std::min(1.f, 0.12f + t * 0.86f)) + (t == 0.f ? 0.8f : 0.f);
        };
        for (int i = 0; i < n; ++i) {
            V3 dir{-std::cos(el) * std::cos(sd), std::cos(el) * std::sin(sd), std::sin(el)};
            V3 q = tp + dir * seg;
            if (!rolling) q.z = std::max(q.z, 4.5f);
            float t0 = float(i) / float(n), t1 = float(i + 1) / float(n);
            add(tp, rad(t0), q, rad(t1), Part::Tail, i == 0 ? 7.f : 1.5f, {-1.f, 0.f, 0.f}, t0, t1);
            tp = q;
            tailBones.push_back(flat(q));
            float u = float(i) / float(n - 1), share = 7.f / float(n) * (0.55f + 0.9f * u);
            el += pose.tailCurl * 1.16f * share;
            sd += (pose.tailSideCurl + pose.tailWave * std::sin(time * 3.2f - u * 3.4f)) * share;
        }
    }

    // Accessories
    switch (s.accessory) {
    case Accessory::None: break;
    case Accessory::Collar:
    case Accessory::Bow: {
        V3 n = mix(pose.chest, pose.head, 0.42f);
        V3 f = normalize(pose.head - pose.chest);
        V3 fw = normalize(V3{f.z, 0.f, -f.x} + V3{0.001f, 0.f, 0.f});
        float r = 12.6f * std::max(s.chub, hs);
        V3 prev = n + fw * r * 0.9f;
        for (int i = 1; i <= 10; ++i) {
            float a = float(i) / 10.f * TWO_PI;
            V3 q = n + (fw * std::cos(a) * 0.9f + V3{0.f, 1.f, 0.f} * std::sin(a)) * r;
            add(prev, 2.6f, q, 2.6f, Part::Acc, 0.f);
            prev = q;
        }
        V3 c = n + fw * (r + 2.5f) - f * 1.f;
        if (s.accessory == Accessory::Collar) {
            add(c - f * 2.5f, 4.f, c - f * 3.f, 4.f, Part::White, 0.f);
        } else {
            for (float y : {1.f, -1.f})
                add(c + V3{0.f, y, 0.f}, 1.6f, c + V3{0.f, y * 8.5f, 0.f} + f * 0.5f, 5.f, Part::Acc, 0.f);
            add(c + fw * 2.f, 2.6f, c + fw * 2.f, 2.5f, Part::White, 0.f);
        }
        break;
    }
    case Accessory::Cape: {
        V3 backDir = normalize(pose.hip - pose.chest);
        V3 n = mix(pose.chest, pose.head, 0.3f);
        for (float y : {0.f, -1.f, 1.f}) {
            float flap = std::sin(time * (4.f + 13.f * wind) + y * 1.3f) * (0.6f + 4.4f * wind);
            V3 a = n + V3{-3.f, y * 7.f, 3.f};
            V3 b = mix(pose.chest, pose.hip, 0.55f) + dorsal * (hr + 1.5f + 5.f * wind) + V3{0.f, y * 9.f, flap * 0.4f};
            V3 c = pose.hip + dorsal * (hr + 0.5f + 9.f * wind) + backDir * (6.f + 10.f * wind) + V3{0.f, y * 12.f, flap};
            V3 d = c + mix(V3{-5.f, y * 2.f, -14.f}, V3{-19.f, y * 3.f, 3.f} + V3{0.f, 0.f, -flap * 1.7f}, wind);
            if (!rolling) { c.z = std::max(c.z, 7.f); d.z = std::max(d.z, 5.f); }
            add(a, 5.f, b, 5.5f, Part::Acc, 3.f);
            add(b, 5.5f, c, 6.f, Part::Acc, 3.f);
            add(c, 6.f, d, 5.f, Part::Acc, 3.f);
        }
        V3 f = normalize(pose.head - pose.chest);
        V3 fw = normalize(V3{f.z, 0.f, -f.x} + V3{0.001f, 0.f, 0.f});
        float r = 12.4f * std::max(s.chub, hs);
        V3 o = mix(pose.chest, pose.head, 0.4f);
        V3 prev = o + fw * r * 0.9f;
        for (int i = 1; i <= 10; ++i) {
            float g = float(i) / 10.f * TWO_PI;
            V3 q = o + (fw * std::cos(g) * 0.9f + V3{0.f, 1.f, 0.f} * std::sin(g)) * r;
            add(prev, 2.8f, q, 2.8f, Part::Acc, 0.f);
            prev = q;
        }
        break;
    }
    case Accessory::Santa: {
        float tilt = std::sin(time * 2.f) * 2.f;
        V3 prev = H(1.f, 12.5f, 14.5f);
        for (int i = 1; i <= 10; ++i) {
            float a = float(i) / 10.f * TWO_PI;
            V3 q = H(1.f + 10.f * -std::sin(a), 12.5f * std::cos(a), 14.5f);
            add(prev, 3.6f, q, 3.6f, Part::White, 0.f);
            prev = q;
        }
        add(H(0.f, 0.f, 17.f), 11.5f, H(-5.f, 4.f, 33.f), 5.5f, Part::Acc, 0.f);
        add(H(-5.f, 4.f, 33.f), 5.5f, H(-12.f, 14.f + tilt, 34.f), 2.6f, Part::Acc, 1.f);
        add(H(-13.f, 18.f + tilt, 30.f), 4.8f, H(-13.f, 18.f + tilt, 30.1f), 4.8f, Part::White, 0.f);
        break;
    }
    }

    // Face frame & uniforms
    V3 hc = proj(world(H(1.2f, 0.f, 0.f)));
    V4 furC = hexRgba(s.fur);
    float lum = dot(V3{furC.x, furC.y, furC.z}, V3{0.3f, 0.59f, 0.11f});
    out.u.headC = V4(hc, R);
    out.u.headF = V4(viewDir(F), 0.f);
    out.u.headL = V4(viewDir(L), 0.f);
    out.u.headU = V4(viewDir(U), 0.f);
    out.u.fur = furC;
    out.u.fur2 = hexRgba(s.fur2);
    out.u.eye = hexRgba(s.eye);
    out.u.pupil = hexRgba(s.pupil);
    out.u.outline = hexRgba(s.outline);
    out.u.inner = hexRgba(s.inner);
    out.u.acc = hexRgba(s.accessoryColor);
    V3 l3{furC.x, furC.y, furC.z};
    V3 line3 = (lum < 0.25f) ? (l3 + (V3(1.f) - l3) * 0.26f) : (l3 * 0.72f);
    out.u.line = V4(line3, 1.f);
    out.u.p1 = V4(float(int(s.pattern)), 3.4f * s.outlineWidth, float(int(eyes)), pose.eyeOpen);
    out.u.p2 = V4(pose.mouth, spinner, s.nose ? 1.f : 0.f, s.eyeSize);
    out.u.p3 = V4(0.17f * shadow, s.pupilSize, float(int(s.animal)), 0.f);
    out.u.view.z = float(out.prims.size());
    out.u.view.w = time;

    out.head = {hc.x, hc.y};
    V2 e1 = flat(H(-4.f, 13.f, 38.f)), e2 = flat(H(-4.f, -13.f, 38.f));
    out.earTop = {hc.x, std::max(e1.y, e2.y)};
    float lead = clamp01((pose.fr.x - pose.fl.x) / 12.f + 0.5f);
    out.paw = flat(mix(pose.fl, pose.fr, lead) + V3{5.f, 0.f, -4.f});

    out.bones.push_back(tailBones);
    out.bones.push_back({flat(pose.hip), flat(mix(pose.hip, pose.chest, 0.5f)), flat(pose.chest), flat(neckEnd), flat(pose.head)});
    out.bones.push_back({flat(pose.head), flat(H(-2.f, 9.f, 14.f)), flat(H(-4.f, 13.f, 36.f))});
    out.bones.push_back({flat(pose.head), flat(H(-2.f, -9.f, 14.f)), flat(H(-4.f, -13.f, 36.f))});
    return out;
}

} // namespace cat
