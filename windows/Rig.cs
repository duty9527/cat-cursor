using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using static M;

[StructLayout(LayoutKind.Sequential)]
struct Prim             // one rounded bone, already projected to the screen
{
    public V4 a, b;     // x, y, depth, radius
    public V4 sh;       // shadow end points on the ground
    public V4 up;       // "back of the cat" direction in view space, w = blend softness
    public V4 info;     // part, t0, t1, which ear (1 or -1)
}
[StructLayout(LayoutKind.Sequential)]
struct Uniforms
{
    public V4 view, headC, headF, headL, headU, fur, fur2, eye, pupil, outline, line, inner, acc;
    public V4 p1;       // pattern, outline width, eye mode, eye open
    public V4 p2;       // mouth, spinner (-1 = none), nose, eye size
    public V4 p3;       // shadow alpha, pupil size, animal, unused
}
enum Part { body = 0, neck, head, foreleg, forelow, hindleg, hindlow, paw, ear, tail, acc, white, muzzle }

sealed class RigFrame
{
    public List<Prim> prims = new List<Prim>(80);
    public Uniforms u;
    public V2 head, earTop, paw;
    public List<V2[]> bones = new List<V2[]>();
}

/// Canvas: 240 x 220 units, ground point of the cat at (120, 58), y up.
sealed class Rig
{
    public const float CanvasW = 240, CanvasH = 220, OriginX = 120, OriginY = 58;
    const float camS = 0.42f, camC = 0.9075f;       // camera looks down about 25 degrees
    public static V2 ProjectGround(float x, float y) => new V2(x, y * camS);

    readonly RigFrame o = new RigFrame();
    readonly Pose pose; readonly float ch, sh, cx, sx, cy, sy; readonly bool rolling;
    V3 F, L, U; float hs;

    Rig(Pose p, float heading)
    {
        pose = p; ch = cos(heading); sh = sin(heading); cx = cos(p.rollX); sx = sin(p.rollX); cy = cos(p.rollY); sy = sin(p.rollY);
        rolling = abs(p.rollX) > 0.01f || abs(p.rollY) > 0.01f;
    }
    V3 Rot(V3 v) { if (!rolling) return v; var a = new V3(v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy); return new V3(a.x, a.y * cx - a.z * sx, a.y * sx + a.z * cx); }
    V3 World(V3 q)
    {
        const float pivot = 23;
        q.z -= pivot; q = Rot(q); q.z += pivot;
        q.x *= 1 - pose.squash * 0.5f; q.y *= 1 - pose.squash * 0.5f; q.z = q.z * (1 + pose.squash) + pose.lift;
        return new V3(q.x * ch - q.y * sh, q.x * sh + q.y * ch, q.z);
    }
    V3 ViewDir(V3 d) { var q = Rot(d); var w = new V3(q.x * ch - q.y * sh, q.x * sh + q.y * ch, q.z); return new V3(w.x, w.y * camS + w.z * camC, -w.y * camC + w.z * camS); }
    static V3 Proj(V3 w) => new V3(w.x + OriginX, w.y * camS + w.z * camC + OriginY, -w.y * camC + w.z * camS);
    static V2 Ground(V3 w) => new V2(w.x + w.z * 0.24f + OriginX, (w.y - w.z * 0.02f) * camS + OriginY - 1);
    V2 Flat(V3 p) { var q = Proj(World(p)); return new V2(q.x, q.y); }
    V3 H(float f, float l, float u) => pose.head + (F * f + L * l + U * u) * hs;

    void Add(V3 a, float ra, V3 b, float rb, Part part, float k, V3? up = null, float t0 = 0, float t1 = 1, float side = 0)
    {
        V3 wa = World(a), wb = World(b); V2 ga = Ground(wa), gb = Ground(wb);
        o.prims.Add(new Prim { a = new V4(Proj(wa), ra), b = new V4(Proj(wb), rb), sh = new V4(ga.x, ga.y, gb.x, gb.y), up = new V4(ViewDir(up ?? new V3(0, 0, 1)), k), info = new V4((float)part, t0, t1, side) });
    }
    void Leg(V3 root, V3 paw, bool front)
    {
        var knee = V3.Mix(root, paw, 0.52f) + new V3(front ? -2 : 4, 0, 0); var foot = paw + new V3(3.2f, 0, 0);
        Add(root, front ? 8 : 9.4f, knee, 6.7f, front ? Part.foreleg : Part.hindleg, 6, t1: 0.5f);
        Add(knee, 6.7f, paw, 6, front ? Part.forelow : Part.hindlow, 4, t0: 0.5f);
        Add(paw, 6.2f, foot, 6, Part.paw, 2);
        o.bones.Add(new[] { Flat(root), Flat(knee), Flat(paw), Flat(foot) });
    }

    public static RigFrame Build(Pose pose, Style s, float heading, EyeMode eyes, float spinner, float time, float shadow = 1) => new Rig(pose, heading).Run(s, eyes, spinner, time, shadow);

    RigFrame Run(Style s, EyeMode eyes, float spinner, float time, float shadow)
    {
        if (s.animal == Animal.sprout) return RunSprout(s, eyes, spinner, time, shadow);

        // Torso
        var axis = (pose.chest - pose.hip).Unit;
        var dorsal = (new V3(-axis.z, 0, axis.x) + new V3(0, 0, 0.001f)).Unit;
        float hr = pose.hipR * s.chub, cr = pose.chestR * s.chub;
        Add(pose.hip, hr, pose.chest, cr, Part.body, 0, dorsal);

        // Head frame
        float cyaw = cos(pose.headYaw), syaw = sin(pose.headYaw), cp = cos(pose.headPitch), sp = sin(pose.headPitch), cr2 = cos(pose.headRoll), sr = sin(pose.headRoll);
        F = new V3(cyaw * cp, syaw * cp, sp); V3 L0 = new V3(-syaw, cyaw, 0), U0 = V3.Cross(F, L0);
        L = L0 * cr2 + U0 * sr; U = U0 * cr2 - L0 * sr; hs = s.head * 1.1f;
        var neckEnd = V3.Mix(pose.chest, pose.head, 0.6f);
        Add(pose.chest, cr * 0.92f, neckEnd, 13 * hs, Part.neck, 9, dorsal);
        float R = 19 * hs;
        Add(H(-1.5f, 0, 2), 18 * hs, H(3, 0, -3), 16 * hs, Part.head, 8, U);
        bool fox = s.animal == Animal.fox;
        if (fox || s.animal == Animal.dog) Add(H(8, 0, -6), 10 * hs, H(fox ? 23 : 19, 0, -7), (fox ? 3.2f : 7) * hs, Part.muzzle, 5, U);
        if (s.animal == Animal.bear) Add(H(8, 0, -6), 9 * hs, H(15, 0, -6), 7 * hs, Part.muzzle, 3, U);

        // Ears
        float e = s.ears, back = pose.earBack;
        foreach (float side in new[] { 1f, -1f })
        {
            if (s.animal == Animal.bunny)
            {
                float flop = 0.12f + back * 0.7f;
                V3 mid = H(-3 - 18 * flop, side * 9, 12 + 22 * e), tip = H(-4 - 46 * flop, side * (11 + 6 * flop), 10 + 46 * e * (1 - flop * 0.5f));
                Add(H(-1, side * 7, 11), 6, mid, 7.2f, Part.ear, 5, F, 0, 0.5f, side);
                Add(mid, 7.2f, tip, 3.6f, Part.ear, 3, F, 0.5f, 1, side);
            }
            else if (s.animal == Animal.bear) Add(H(-2, side * 12, 12), 7 * e, H(-3 - 4 * back, side * 14, 17), 7 * e, Part.ear, 2, F, side: side);
            else if (s.animal == Animal.dog)
            {
                Add(H(-2, side * 13, 12), 6, H(-3 - 6 * back, side * 20, 6), 7.5f * e, Part.ear, 3, F, t1: 0.5f, side: side);
                Add(H(-3 - 6 * back, side * 20, 6), 7.5f * e, H(-2 - 12 * back, side * 21, 6 - 15 * e), 6 * e, Part.ear, 2, F, t0: 0.5f, side: side);
            }
            else
            {   // Two bones, wide in the middle, for a leaf shape instead of a spike.
                float tall = (24 - 6 * back) * e * (1 - pose.tuck * 0.55f);
                V3 mid = H(-2.5f - 4 * back, side * (11 + 2 * back), 9 + tall * 0.5f), tip = H(-4 - 11 * back, side * (13 + 6 * back), 9 + tall);
                Add(H(-2, side * 9, 7), 10.5f, mid, 6.9f, Part.ear, 6, F, 0, 0.5f, side);
                Add(mid, 6.9f, tip, 1.5f + pose.tuck * 3, Part.ear, 5, F, 0.5f, 1, side);
            }
        }

        Leg(pose.chest + new V3(0, 6, -3), pose.fl, true); Leg(pose.chest + new V3(0, -6, -3), pose.fr, true);
        Leg(pose.hip + new V3(-1, 7, -3), pose.hl, false); Leg(pose.hip + new V3(-1, -7, -3), pose.hr, false);

        // Tail
        var tp = pose.hip + pose.tailBase; float el = pose.tailUp, sd = pose.tailSide;
        var tail = new List<V2> { Flat(pose.hip), Flat(tp) };
        if (s.animal == Animal.bunny || s.animal == Animal.bear)
        {
            var n = pose.hip + new V3(-hr * 0.95f, 0, 4);
            Add(n, 7 * s.tail, n + new V3(-1, 0, 1), 7 * s.tail, s.animal == Animal.bunny ? Part.white : Part.tail, 1);
        }
        else
        {
            const int n = 18; float seg = 60 * s.tail * (1 - pose.tuck * 0.55f) / n;
            float Rad(float t) => 5.2f - 2.2f * t + (s.fluff - 1) * 4.2f * sin(PI * min(1, 0.12f + t * 0.86f)) + (t == 0 ? 0.8f : 0);
            for (int i = 0; i < n; i++)
            {
                var q = tp + new V3(-cos(el) * cos(sd), cos(el) * sin(sd), sin(el)) * seg;
                if (!rolling) q.z = max(q.z, 4.5f);
                float t0 = (float)i / n, t1 = (float)(i + 1) / n;
                Add(tp, Rad(t0), q, Rad(t1), Part.tail, i == 0 ? 7 : 1.5f, new V3(-1, 0, 0), t0, t1);
                tp = q; tail.Add(Flat(q));
                // Curls more towards the tip, with a slow wave running down it.
                float w = (float)i / (n - 1), share = 7f / n * (0.55f + 0.9f * w);
                el += pose.tailCurl * 1.16f * share; sd += (pose.tailSideCurl + pose.tailWave * sin(time * 3.2f - w * 3.4f)) * share;
            }
        }

        // Accessories
        if (s.accessory == Accessory.collar || s.accessory == Accessory.bow)
        {
            V3 n = V3.Mix(pose.chest, pose.head, 0.42f), f = (pose.head - pose.chest).Unit, fw = (new V3(f.z, 0, -f.x) + new V3(0.001f, 0, 0)).Unit;
            float r = 12.6f * max(s.chub, hs); var prev = n + fw * (r * 0.9f);
            for (int i = 1; i <= 10; i++) { float a = i / 10f * 2 * PI; var q = n + (fw * (cos(a) * 0.9f) + new V3(0, 1, 0) * sin(a)) * r; Add(prev, 2.6f, q, 2.6f, Part.acc, 0); prev = q; }
            var c = n + fw * (r + 2.5f) - f;
            if (s.accessory == Accessory.collar) Add(c - f * 2.5f, 4, c - f * 3, 4, Part.white, 0);
            else
            {
                foreach (float y in new[] { 1f, -1f }) Add(c + new V3(0, y, 0), 1.6f, c + new V3(0, y * 8.5f, 0) + f * 0.5f, 5, Part.acc, 0);
                Add(c + fw * 2, 2.6f, c + fw * 2, 2.5f, Part.white, 0);
            }
        }
        else if (s.accessory == Accessory.santa)
        {
            float tilt = sin(time * 2) * 2; var prev = H(1, 12.5f, 14.5f);
            for (int i = 1; i <= 10; i++) { float a = i / 10f * 2 * PI; var q = H(1 + 10 * -sin(a), 12.5f * cos(a), 14.5f); Add(prev, 3.6f, q, 3.6f, Part.white, 0); prev = q; }
            Add(H(0, 0, 17), 11.5f, H(-5, 4, 33), 5.5f, Part.acc, 0);
            Add(H(-5, 4, 33), 5.5f, H(-12, 14 + tilt, 34), 2.6f, Part.acc, 1);
            Add(H(-13, 18 + tilt, 30), 4.8f, H(-13, 18 + tilt, 30.1f), 4.8f, Part.white, 0);
        }

        // Face frame, colours and switches for the shader
        var hc = Proj(World(H(1.2f, 0, 0))); var fur = Style.Vec(s.fur); float lum = fur.x * 0.3f + fur.y * 0.59f + fur.z * 0.11f;
        float Line(float x) => lum < 0.25f ? x + (1 - x) * 0.26f : x * 0.72f;
        o.u.headC = new V4(hc, R); o.u.headF = new V4(ViewDir(F), 0); o.u.headL = new V4(ViewDir(L), 0); o.u.headU = new V4(ViewDir(U), 0);
        o.u.fur = fur; o.u.fur2 = Style.Vec(s.fur2); o.u.eye = Style.Vec(s.eye); o.u.pupil = Style.Vec(s.pupil);
        o.u.outline = Style.Vec(s.outline); o.u.inner = Style.Vec(s.inner); o.u.acc = Style.Vec(s.accessoryColor);
        o.u.line = new V4(Line(fur.x), Line(fur.y), Line(fur.z), 1);
        o.u.p1 = new V4((int)s.pattern, 3.4f * s.outlineWidth, (int)eyes, pose.eyeOpen);
        o.u.p2 = new V4(pose.mouth, spinner, s.nose ? 1 : 0, s.eyeSize);
        o.u.p3 = new V4(0.17f * shadow, s.pupilSize, (int)s.animal, 0);
        o.u.view.z = o.prims.Count; o.u.view.w = time;
        o.head = new V2(hc.x, hc.y); o.earTop = new V2(hc.x, max(Flat(H(-4, 13, 38)).y, Flat(H(-4, -13, 38)).y));
        o.paw = Flat(V3.Mix(pose.fl, pose.fr, clamp01((pose.fr.x - pose.fl.x) / 12 + 0.5f)) + new V3(5, 0, -4));
        o.bones.Add(tail.ToArray());
        o.bones.Add(new[] { Flat(pose.hip), Flat(V3.Mix(pose.hip, pose.chest, 0.5f)), Flat(pose.chest), Flat(neckEnd), Flat(pose.head) });
        o.bones.Add(new[] { Flat(pose.head), Flat(H(-2, 9, 14)), Flat(H(-4, 13, 36)) }); o.bones.Add(new[] { Flat(pose.head), Flat(H(-2, -9, 14)), Flat(H(-4, -13, 36)) });
        return o;
    }

    RigFrame RunSprout(Style s, EyeMode eyes, float spinner, float time, float shadow)
    {
        float Mix(float a, float b, float t) => a + (b - a) * t;
        float sitAmt = clamp01((30 - pose.hip.z) / 14);
        float sleepAmt = clamp01((24 - pose.chest.z) / 10);
        float bowAmt = clamp01((30 - pose.chest.z) / 12) * (1 - sleepAmt) * (1 - pose.tuck);
        float stand = (1 - sleepAmt) * (1 - pose.tuck);

        var hipS = new V3(-0.5f, pose.hip.y * 0.40f, Mix(22.5f, 16.0f, sitAmt) + (pose.hip.z - 33) * 0.24f * (1 - sitAmt));
        var chestS = new V3(0.2f + bowAmt * 4.5f + (pose.chest.x - 11) * 0.24f, pose.chest.y * 0.40f,
                            Mix(34.5f, 26.5f, sitAmt) - bowAmt * 2.5f + (pose.chest.z - 34) * 0.24f * (1 - sitAmt));
        var headS = new V3(1.2f + bowAmt * 5.5f + (pose.head.x - 23) * 0.22f, pose.head.y * 0.46f,
                           Mix(77.0f, 67.0f, sitAmt) - bowAmt * 4.5f + (pose.head.z - 58) * 0.24f * (1 - sitAmt));

        var hipP = V3.Mix(V3.Mix(hipS, new V3(-8, 0, 13), sleepAmt), new V3(-4, 0, 20), pose.tuck);
        var chestP = V3.Mix(V3.Mix(chestS, new V3(4, 0, 16), sleepAmt), new V3(4, 0, 25), pose.tuck);
        var headP = V3.Mix(V3.Mix(headS, new V3(12, 2, 39), sleepAmt), new V3(5, 0, 40), pose.tuck);

        float tw = 7.4f * s.chub, tr = 9.2f * s.chub;
        var tAxis = (chestP - hipP + new V3(0, 0, 0.001f)).Unit;
        var dorsal = (new V3(-tAxis.z, 0, tAxis.x) + new V3(0.001f, 0, 0.001f)).Unit;
        Add(hipP + new V3(0, -tw, 0), tr, hipP + new V3(0, tw, 0), tr, Part.body, 0, dorsal, 0, 0.5f);
        Add(chestP + new V3(0, -tw, 0), tr, chestP + new V3(0, tw, 0), tr, Part.body, 0, dorsal, 0.5f, 1);
        Add(hipP + new V3(0, -tw, 0), tr, chestP + new V3(0, -tw, 0), tr, Part.body, 0, dorsal);
        Add(hipP + new V3(0, tw, 0), tr, chestP + new V3(0, tw, 0), tr, Part.body, 0, dorsal);

        float cyaw = cos(pose.headYaw), syaw = sin(pose.headYaw), cp = cos(pose.headPitch * 0.55f), sp = sin(pose.headPitch * 0.55f), cr2 = cos(pose.headRoll), sr = sin(pose.headRoll);
        F = new V3(cyaw * cp, syaw * cp, sp); V3 L0 = new V3(-syaw, cyaw, 0), U0 = V3.Cross(F, L0);
        L = L0 * cr2 + U0 * sr; U = U0 * cr2 - L0 * sr; hs = s.head;
        float maneS = 0.78f + 0.22f * s.ears * (1 - pose.tuck * 0.18f);
        V3 SH(float f, float l, float u) => headP + (F * f + L * l + U * u) * hs;

        // Single clean analytic 4-leaf clover head anchor (shader draws C-infinity clover mane + organic white face)
        Add(SH(2.0f, 0, 0), 32.0f * hs * maneS, SH(2.0f, 0, 0.1f), 32.0f * hs * maneS, Part.head, 0, U, maneS, hs);

        void BLeg(V3 origFoot, float side)
        {
            var d = origFoot - new V3(-20, side * 7.5f, 5);
            float legR = 6.5f * (0.85f + 0.15f * s.chub);
            float legY = side * (tw + tr - legR);
            var standFoot = new V3(d.x * 0.45f, legY, legR + max(0, d.z) * 0.95f);
            var foot = V3.Mix(V3.Mix(V3.Mix(standFoot, new V3(9.5f, legY, legR + 0.5f), sitAmt), new V3(-6, side * 9.5f, legR), sleepAmt), new V3(2, side * 7, 9), pose.tuck);
            var root = hipP + new V3(0, legY, -0.5f);
            var knee = V3.Mix(root, foot, 0.36f) + new V3(0.20f * (1 - sleepAmt), 0, 0);
            var toe = foot + new V3(0.10f, 0, 0);
            Add(root, legR, knee, legR, Part.hindleg, 0, t1: 0.5f);
            Add(knee, legR, foot, legR, Part.hindlow, 0, t0: 0.5f);
            Add(foot, legR, toe, legR * 0.98f, Part.paw, 0);
            o.bones.Add(new[] { Flat(root), Flat(knee), Flat(foot), Flat(toe) });
        }
        BLeg(pose.hl, 1); BLeg(pose.hr, -1);

        void BArm(V3 origPaw, float side)
        {
            var d = origPaw - new V3(13, side * 7, 5);
            float reach = clamp01((d.x - 6) / 14);
            float shY = side * (tw + tr - 0.5f);
            var standHand = new V3(0.8f + d.x * 0.85f, side * (tw + tr + 2.8f - reach * 8.5f) + d.y * 0.25f, 21.8f + d.z * 0.85f + max(0, d.x) * 0.28f);
            var hand = V3.Mix(V3.Mix(V3.Mix(standHand, new V3(8.5f, side * (tw + tr + 2.2f), 19.0f), sitAmt * (1 - reach)), new V3(11, side * 8, 7), sleepAmt), new V3(9, side * 6, 14), pose.tuck);
            var shoulder = chestP + new V3(0.4f, shY, 0.8f);
            var elbow = V3.Mix(shoulder, hand, 0.50f) + new V3(-0.1f, side * 0.35f, 0.3f);
            var tip = hand + (hand - elbow + new V3(0, 0, -0.001f)).Unit * 0.4f;
            Add(shoulder, 5.0f, elbow, 4.8f, Part.foreleg, 1.4f, t1: 0.5f, side: side);
            Add(elbow, 4.8f, hand, 4.6f, Part.forelow, 0, t0: 0.5f, side: side);
            Add(hand, 4.6f, tip, 4.5f, Part.paw, 0, side: side);
            o.bones.Add(new[] { Flat(shoulder), Flat(elbow), Flat(hand), Flat(tip) });
        }
        BArm(pose.fl, 1); BArm(pose.fr, -1);

        var tp = hipP + new V3(-4.2f, (tw + tr - 1.5f) * stand, -9.8f * stand);
        float el = Mix(-0.14f, pose.tailUp * 0.20f, 0.20f), sd = 1.55f * stand + pose.tailSide * 0.35f;
        var tail = new List<V2> { Flat(hipP), Flat(tp) };
        const int tn = 12; float tSeg = 17.5f * s.tail * (1 - pose.tuck * 0.5f) / tn;
        for (int i = 0; i < tn; i++)
        {
            var q = tp + new V3(-cos(el) * cos(sd), cos(el) * sin(sd), sin(el)) * tSeg;
            if (!rolling) q.z = max(q.z, 5.5f);
            float t0 = (float)i / tn, t1 = (float)(i + 1) / tn;
            Add(tp, Mix(2.75f, 2.50f, t0), q, Mix(2.75f, 2.50f, t1), Part.tail, 0, new V3(-1, 0, 0), t0, t1);
            tp = q; tail.Add(Flat(q));
            float w = (float)i / (tn - 1);
            el += (0.105f + pose.tailCurl * 0.14f) * (0.45f + 1.05f * w);
            sd += (-0.015f * stand + pose.tailSideCurl * 0.14f + pose.tailWave * sin(time * 3.2f - w * 3.0f)) * 0.18f;
        }
        float tuftS = 0.86f + 0.14f * s.fluff;
        var tuftC = tp + new V3(0.8f, 3.8f * stand, 2.5f);
        Add(tuftC, 8.4f * tuftS, tuftC + new V3(0.2f, 0, 0.1f), 8.4f * tuftS, Part.tail, 0, new V3(-1, 0, 0), 0.9f, 1, 2);

        if (s.accessory == Accessory.collar || s.accessory == Accessory.bow)
        {
            V3 n = chestP + new V3(2, 0, 4.5f); float r = 11.5f * max(s.chub, hs);
            var prev = n + new V3(r * 0.72f, 0, 0);
            for (int i = 1; i <= 10; i++) { float a = i / 10f * 2 * PI; var q = n + new V3(cos(a) * r * 0.72f, sin(a) * r, 0); Add(prev, 2.2f, q, 2.2f, Part.acc, 0); prev = q; }
            var c = n + new V3(r * 0.85f, 0, -0.5f);
            if (s.accessory == Accessory.collar) Add(c, 3.6f, c + new V3(0.5f, 0, -0.5f), 3.6f, Part.white, 0);
            else
            {
                foreach (float y in new[] { 1f, -1f }) Add(c + new V3(0, y, 0), 1.5f, c + new V3(0.5f, y * 7.5f, 0), 4.4f, Part.acc, 0);
                Add(c + new V3(1.5f, 0, 0), 2.2f, c + new V3(1.5f, 0, 0.1f), 2.2f, Part.white, 0);
            }
        }
        else if (s.accessory == Accessory.santa)
        {
            float tilt = sin(time * 2) * 2; var prev = SH(2, 14, 40);
            for (int i = 1; i <= 10; i++) { float a = i / 10f * 2 * PI; var q = SH(2 + 10 * -sin(a), 14 * cos(a), 40); Add(prev, 3.8f, q, 3.8f, Part.white, 0); prev = q; }
            Add(SH(2, 0, 42), 11.5f, SH(-3, 4, 57), 5.5f, Part.acc, 0);
            Add(SH(-3, 4, 57), 5.5f, SH(-10, 14 + tilt, 58), 2.6f, Part.acc, 1);
            Add(SH(-11, 18 + tilt, 54), 4.8f, SH(-11, 18 + tilt, 54.1f), 4.8f, Part.white, 0);
        }

        var hc = Proj(World(SH(2.0f, 0, 0)));
        o.u.headC = new V4(hc, 22.0f * hs); o.u.headF = new V4(ViewDir(F), 0); o.u.headL = new V4(ViewDir(L), 0); o.u.headU = new V4(ViewDir(U), 0);
        o.u.fur = Style.Vec(s.fur); o.u.fur2 = Style.Vec(s.fur2); o.u.eye = Style.Vec(s.eye); o.u.pupil = Style.Vec(s.pupil);
        o.u.outline = Style.Vec(s.outline); o.u.inner = Style.Vec(s.inner); o.u.acc = Style.Vec(s.accessoryColor);
        o.u.line = Style.Vec(s.inner);
        o.u.p1 = new V4((int)s.pattern, 3.2f * s.outlineWidth, (int)eyes, pose.eyeOpen);
        o.u.p2 = new V4(pose.mouth, spinner, s.nose ? 1 : 0, s.eyeSize);
        o.u.p3 = new V4(0.17f * shadow, s.pupilSize, (int)s.animal, maneS);
        o.u.view.z = o.prims.Count; o.u.view.w = time;
        o.head = new V2(hc.x, hc.y); o.earTop = new V2(hc.x, max(Flat(SH(0, 14, 44)).y, Flat(SH(0, -14, 44)).y));
        o.paw = Flat(V3.Mix(new V3(16, 14, 20), new V3(16, -14, 20), clamp01((pose.fr.x - pose.fl.x) / 12 + 0.5f)) * stand + new V3(12, 0, 8) * (1 - stand));
        o.bones.Add(tail.ToArray());
        o.bones.Add(new[] { Flat(hipP), Flat(chestP), Flat(headP) });
        return o;
    }
}
