import AppKit
import Metal
import QuartzCore

private let shaderSource = """
#include <metal_stdlib>
using namespace metal;
struct Prim { float4 a, b, sh, up, info; };
struct U { float4 view, headC, headF, headL, headU, fur, fur2, eye, pupil, outline, line, inner, acc, p1, p2, p3; };
struct V { float4 pos [[position]]; };
vertex V vs(uint i [[vertex_id]]) { float2 p = float2((i << 1) & 2, i & 2); V o; o.pos = float4(p * 2 - 1, 0, 1); return o; }

static float cross2(float2 a, float2 b) { return a.x * b.y - a.y * b.x; }
// Exact distance to a capsule whose ends have different radii.
static float cone(float2 p, float2 a, float2 b, float ra, float rb) {
    float2 ba = b - a; float l2 = dot(ba, ba), dr = ra - rb;
    if (l2 <= dr * dr + 1e-4) return min(length(p - a) - ra, length(p - b) - rb);
    float l = sqrt(l2); float2 d = ba / l, q = p - a; float2 w = float2(abs(cross2(d, q)), dot(d, q));
    float s = dr / l, c = sqrt(1 - s * s), k = dot(w, float2(-s, c));
    if (k < 0) return length(w) - ra;
    if (k > c * l) return length(w - float2(0, l)) - rb;
    return dot(w, float2(c, s)) - ra;
}
static float smin(float a, float b, float k) { if (k < .01) return min(a, b); float h = max(k - abs(a - b), 0.0) / k; return min(a, b) - h * h * k * .25; }
static float smax(float a, float b, float k) { return -smin(-a, -b, k); }
static float cover(float d, float aa) { return clamp(.5 - d / aa, 0.0, 1.0); }
static float hash(float2 p) { return fract(sin(dot(p, float2(41.3, 289.1))) * 43758.5); }
static float sdBox2(float2 p, float2 b) { float2 q = abs(p) - b; return length(max(q, float2(0.0))) + min(max(q.x, q.y), 0.0); }

static float sdCloverHead(float2 p, float sc) {
    float2 ap = float2(abs(p.x), p.y) / max(sc, 1e-3);
    float dTop = length(ap - float2(15.0, 23.6)) - 19.4;
    float dUpS = length(ap - float2(27.8, 12.0)) - 18.0;
    float dLoS = length(ap - float2(27.0, -9.6)) - 17.2;
    float dBot = length(ap - float2(13.0, -21.6)) - 16.5;
    float dCore = length(ap / float2(1.06, 1.0)) - 31.2;
    float dUpperLeaf = smin(dTop, dUpS, 0.85);
    float dLowerLeaf = smin(dLoS, dBot, 0.85);
    float dSide = smin(dUpperLeaf, dLowerLeaf, 0.65);
    float dTopL = length(float2(p.x / max(sc, 1e-3) + 15.0, ap.y - 23.6)) - 19.4;
    float dBotL = length(float2(p.x / max(sc, 1e-3) + 13.0, ap.y + 21.6)) - 16.5;
    float dTopPair = smin(dTop, dTopL, 0.65);
    float dBotPair = smin(dBot, dBotL, 0.65);
    return min(min(dSide, min(dTopPair, dBotPair)), dCore) * sc;
}

static float sdSproutFace(float2 p, float s) {
    float rx = 29.8 * s;
    float tTop = smoothstep(-5.0 * s, 5.0 * s, p.y);
    float ry = mix(22.4, 20.6, tTop) * s;
    float pw = mix(2.12, 2.75, tTop);
    float2 q = max(abs(p) / float2(rx, ry), float2(1e-4));
    float v = pow(pow(q.x, pw) + pow(q.y, pw), 1.0 / pw);
    float2 grad = pow(q, float2(pw - 1.0)) / float2(rx, ry);
    float gLen = length(grad) * pow(max(v, 1e-4), 1.0 - pw);
    return (v - 1.0) / max(gLen, 1e-4);
}

static float sdMiniClover(float2 p, float rad) {
    float2 q = float2(p.x * 0.961 - p.y * 0.276, p.x * 0.276 + p.y * 0.961);
    float2 ap = abs(q) / max(rad, 1e-3);
    float dLobeA = length(ap - float2(0.24, 0.50)) - 0.40;
    float dLobeB = length(ap - float2(0.50, 0.24)) - 0.40;
    float dHeart = smin(dLobeA, dLobeB, 0.08);
    float dBase = cone(ap, float2(0.0, 0.0), float2(0.36, 0.36), 0.33, 0.42);
    return smin(dHeart, dBase, 0.08) * rad;
}

static float4 shade(float2 at, constant U &u, constant Prim *pr) {
    float s = u.view.x, aa = 1.3 / s;
    float2 p = float2(at.x, u.view.y - at.y) / s;
    int n = int(u.view.z);
    float D = 1e3, best = -1e4, nearest = 1e3, S = 1e3, dh = 1e3, headZ = -1e4, dl = 1e3, legZ = -1e4;
    float dEar = 1e3, dEar2 = 1e3, contact = 1e3;
    float dBody = 1e3, dClover = 1e3, dTuft = 1e3;
    int win = 0, near = 0; float wt = 0, nt = 0; float3 nrm = float3(0, 0, 1);

    float3 vF = u.headF.xyz, vL = u.headL.xyz, vU = u.headU.xyz;
    float spHs = max(u.headC.w / 22.0, 0.1);
    float spMane = (u.p3.z == 5.0 && u.p3.w > 0.1) ? u.p3.w : 1.0;
    float2 spU2 = (length(vU.xy) > 1e-3) ? normalize(vU.xy) : float2(0.0, 1.0);
    float2 spL2 = float2(spU2.y, -spU2.x);
    float spFx = mix(0.64, 1.0, abs(vF.z));
    float2 spCloverP = float2(0.0);
    if (u.p3.z == 5.0) {
        float2 dpH = p - u.headC.xy;
        spCloverP = float2(dot(dpH, spL2) / spFx, dot(dpH, spU2));
        dClover = sdCloverHead(spCloverP, spHs * spMane) * sqrt(spFx);
    }

    for (int i = 0; i < n; i++) {
        constant Prim &q = pr[i];
        int part = int(q.info.x);
        float d = cone(p, q.a.xy, q.b.xy, q.a.w, q.b.w);
        if (u.p3.z == 5.0) {
            if (part == 2) d = dClover;
            else if (part == 9 && q.info.w > 1.5) { d = sdMiniClover(p - q.a.xy, q.a.w); dTuft = d; }
        }
        D = smin(D, d, q.up.w);
        float2 ba = q.b.xy - q.a.xy; float t = clamp(dot(p - q.a.xy, ba) / max(dot(ba, ba), 1e-3), 0.0, 1.0);
        float r = mix(q.a.w, q.b.w, t), z = mix(q.a.z, q.b.z, t);
        if (d < nearest) { nearest = d; near = i; nt = t; }
        if (d < 0) {
            float2 off = p - mix(q.a.xy, q.b.xy, t);
            float h = (u.p3.z == 5.0 && part == 2)
                ? sqrt(max(1.0 - clamp(dot(spCloverP / (45.0 * spHs * spMane), spCloverP / (45.0 * spHs * spMane)), 0.0, 1.0), 0.0)) * 28.0 * spHs
                : sqrt(max(r * r - dot(off, off), 0.0));
            float zz = z + h;
            if (u.p3.z == 5.0 && part == 2) zz += 12.0;
            if (u.p3.z == 5.0 && part == 9 && q.info.w > 1.5) zz += 8.0;
            if (zz > best) { best = zz; win = i; wt = t; nrm = float3(off, h) / max(r, 1e-4); }
        }
        if (part == 2) { if (d < dh) { dh = d; headZ = z; } }
        if ((part == 4 || part == 6) && d > 0 && d < dl) { dl = d; legZ = z; }
        if (part == 8) { if (q.info.w > 0) dEar = min(dEar, d); else dEar2 = min(dEar2, d); }
        if (u.p3.z == 5.0 && (part == 0 || part == 5 || part == 6 || (part == 7 && abs(q.info.w) <= 0.5))) {
            dBody = smin(dBody, d, q.up.w);
        }
        // The shadow lies on the ground, so it is as squashed as the ground is.
        float2 gy = float2(1, 2.1); float ds = cone(p * gy, q.sh.xy * gy, q.sh.zw * gy, q.a.w * .85, q.b.w * .85);
        S = smin(S, ds, 6); if (part == 7) contact = min(contact, ds);
    }
    if (best < -9e3) { win = near; wt = nt; best = mix(pr[win].a.z, pr[win].b.z, wt); }
    constant Prim &w = pr[win];
    int part = int(w.info.x), pat = int(u.p1.x);
    float T = mix(w.info.y, w.info.z, wt), dorsal = dot(nrm, w.up.xyz);
    float2 hq = (p - u.headC.xy) / u.headC.w; float hh = 1 - dot(hq, hq);
    float3 hv = float3(hq, sqrt(max(hh, 0.0)));
    float f = dot(hv, vF), l = dot(hv, vL), uu = dot(hv, vU);
    float dSproutFace = 1e3;
    bool isHead = part == 2 || part == 12;
    if (u.p3.z == 5.0) {
        float faceVisF = smoothstep(-0.08, 0.25, vF.z);
        if (faceVisF > 0.01) {
            float2 dpH = p - u.headC.xy;
            float shiftX = dot(vF.xy, spL2) * 14.0 * spHs;
            float shiftY = dot(vF.xy, spU2) * 10.0 * spHs;
            float faceFx = mix(0.45, 1.0, smoothstep(0.0, 0.85, vF.z));
            float2 fP = float2((dot(dpH, spL2) - shiftX) / faceFx, dot(dpH, spU2) - shiftY + 1.4 * spHs);
            dSproutFace = max(sdSproutFace(fP, spHs) * faceFx, dClover + 3.0 * spHs);
            l = fP.x / (22.0 * spHs);
            uu = fP.y / (22.0 * spHs);
            f = vF.z;
            hh = (part == 2 && dSproutFace < 0.0) ? 1.0 : -1.0;
        } else {
            hh = -1.0; f = -1.0;
        }
        isHead = (part == 2 && dSproutFace < 0.0);
    }

    float3 col = u.fur.rgb; float m = 0;
    if (part <= 9 || part == 12) {
        if (pat == 1) {
            float wv = .04 * sin(dorsal * 5);
            if (part == 0 || part == 1) { float b = abs(fract((T + (part == 1 ? .1 : 0.0) + wv) * 3.4) - .5) * 2; m = smoothstep(0.0, .12, b - mix(1.02, .60, clamp(dorsal * .75 + .55, 0.0, 1.0))); }
            else if (part == 9) { float b = abs(fract(T * 5.5) - .5) * 2; m = smoothstep(.0, .15, b - .5); }
            else if (part >= 3 && part <= 6) { float b = abs(fract(T * 4 + .2) - .5) * 2; m = smoothstep(.0, .15, b - .72) * step(.2, T); }
            else if (part == 2 && hh > 0) {
                float a = max(0.0, 1 - smoothstep(.35, .95, uu));
                for (int k = -1; k <= 1; k++) { float len = k == 0 ? .30 : .42; m = max(m, (1 - smoothstep(.03, .065, abs(l - k * .2))) * smoothstep(len, len + .08, uu)); }
                if (abs(l) > .72) m = max(m, 1 - smoothstep(.03, .06, min(abs(uu - .02), abs(uu + .24))));
                (void)a;
            }
        } else if (pat == 2) {
            if (part == 0) m = smoothstep(.12, .2, -dorsal - .1);
            if (part == 1) m = smoothstep(.0, .1, -dorsal - .15);
            if (part == 7) m = 1;
            if (part == 4 || part == 6) m = smoothstep(.72, .76, T);
            if (part == 9) m = smoothstep(.74, .76, T);
            if (part == 2 && hh > 0 && f > 0) m = max(smoothstep(.0, .06, .50 - length(float2(l * .95, uu + .52))), smoothstep(0.0, .03, .10 - abs(l) - max(0.0, uu) * .12) * step(uu, .7) * step(-.5, uu) * (u.p3.z == 1 ? 0.0 : 1.0));
            if (part == 12) m = step(dorsal, .25);
        } else if (pat == 3) {
            if (part == 0) m = step(.42, sin(T * 6.5 + 1.2) * .7 + dorsal * .75);
            if (part == 2 && hh > 0) m = step(.0, l * 1.1 + uu * .55 - .28 + .06 * sin(uu * 9));
            if (part == 8) m = w.info.w > 0 ? 1 : 0;
            if (part == 9) m = step(.35, T);
            if (part == 5) m = step(T, .3);
            if (u.p3.z == 4 && part == 8) m = 1;
        } else if (pat == 4) {
            if (part >= 7 && part <= 9) m = 1;
            if (part == 4 || part == 6) m = smoothstep(.45, 1.0, T);
            if (part == 2 && hh > 0) m = 1 - smoothstep(.45, .95, length(float2(l, uu + .22)) + (f < 0 ? 1.0 : 0.0));
            if (part == 12) m = 1;
        } else if (pat == 5) {
            float2 g = part == 2 ? float2(l, uu) * 2.6 + 7 : float2(T * 4 + part * 3.1, dorsal * 2.1 + 9);
            float2 c = floor(g), o = fract(g) - .5; float r = hash(c);
            m = r > .3 ? 1 - smoothstep(.2, .28, length(o - (r - .5) * .3)) : 0;
            if (part == 2 && f > .3 && uu < .25) m = 0;
            if (part == 7) m = 0;
        } else if (pat >= 6) {                                                 // hero suit
            if (part <= 1 || (part >= 3 && part <= 7)) m = 1;
            if (part == 2 && hh > 0 && f > 0) {
                float se = aa / u.headC.w;
                if (pat == 6) m = cover(max(abs(uu - .03) - .27 + .10 * abs(l) - .05 * smoothstep(.12, .0, abs(l)), abs(l) - .93), se * 1.5);   // eye mask
                else m = 1 - cover(length(float2(l * .92, uu + .62)) - .46, se * 1.5);                       // hood, open around the mouth
            } else if (part == 2 && pat == 7) m = 1;
            if (part == 2 && pat == 6 && hh > 0 && f <= 0) m = 1 - smoothstep(.08, .12, abs(uu - .03));       // the mask's band goes round
            if (part == 8 && pat == 7) m = 1;
        }
        col = mix(col, u.fur2.rgb, clamp(m, 0.0, 1.0));
        if (pat >= 6) {                                                        // boots and belt in the cape's colour
            float ac = part == 7 ? 1.0 : (part == 4 || part == 6) ? smoothstep(.70, .74, T) : part == 0 ? 1 - smoothstep(.055, .075, abs(T - .30)) : 0.0;
            col = mix(col, u.acc.rgb, ac);
        }
        if (u.p3.z == 1 && part == 7 && pat < 6) col = u.inner.rgb;                       // fox socks
        if (u.p3.z == 3 && part == 12) col = u.fur2.rgb;                       // bear muzzle
        if (u.p3.z == 5 && pat < 6) {
            if (part == 4 || (part == 7 && abs(w.info.w) > 0.5)) {
                float2 hAxis2 = (part == 4 && length(w.a.xy - w.b.xy) > 0.2) ? normalize(w.a.xy - w.b.xy) : float2(0.0, 1.0);
                float2 hRef2 = (part == 4) ? w.b.xy : w.a.xy;
                col = mix(col, u.fur2.rgb, cover(dot(p - hRef2, hAxis2) - 1.5, aa));
            } else if (part == 6 || (part == 7 && abs(w.info.w) <= 0.5)) {
                float2 tU2 = (n >= 2 && length(pr[1].a.xy + pr[1].b.xy - pr[0].a.xy - pr[0].b.xy) > 0.5)
                    ? normalize(0.5 * (pr[1].a.xy + pr[1].b.xy) - 0.5 * (pr[0].a.xy + pr[0].b.xy))
                    : float2(0.0, 1.0);
                float2 fRef2 = (part == 6) ? w.b.xy : w.a.xy;
                col = mix(col, u.fur2.rgb, cover(dot(p - fRef2, tU2) - 2.9, aa));
            }
        }
        if (part == 8 && u.p3.z != 4 && u.p3.z != 5) {                         // inside of the ear
            float d = w.info.w > 0 ? dEar : dEar2, low = u.p3.z == 3 ? 1.0 : smoothstep(.12, .5, T);
            col = mix(col, u.inner.rgb, cover(d + 2.9, aa * 2) * smoothstep(.15, .4, vF.z) * low);
        }
    } else if (part == 10) col = u.acc.rgb * mix(.86, 1.0, clamp(nrm.y + .7, 0.0, 1.0));
    else if (part == 11) col = float3(.985, .98, .96) * mix(.9, 1.0, clamp(nrm.y + .8, 0.0, 1.0));
    if (part == 11 && u.p2.z < 5 && u.p3.w == 1 && u.p3.z != 5) col = float3(.95, .75, .25) * mix(.8, 1.05, clamp(nrm.y + .7, 0.0, 1.0));

    if (u.p3.z == 5) {
        col *= mix(float3(.98, .99, .97), float3(1), smoothstep(-3.0, -.4, (p.y - u.headC.y) / u.headC.w));

        if (part == 2) {
            float lx = spCloverP.x / spHs, uy = spCloverP.y / spHs;
            float creaseA = max(aa / spHs, 0.38);
            float dVert = abs(lx);
            float dxSide = max(abs(lx) - 24.0, 0.0);
            float hCurve = -1.6 + dxSide * dxSide * 0.0085;
            float dHoriz = abs(uy - hCurve);
            float vertMask = smoothstep(4.0, 12.0, abs(uy));
            float horizMask = smoothstep(14.0, 22.0, abs(lx));
            float3 shadeGreen = mix(col, u.line.rgb, 0.22);
            float shV = smoothstep(6.5, 0.5, lx) * smoothstep(-0.5, 0.8, lx) * vertMask;
            float shH = smoothstep(-6.5, -0.5, uy - hCurve) * smoothstep(0.5, -0.8, uy - hCurve) * horizMask;
            col = mix(col, shadeGreen, max(shV, shH) * 0.88);
            col = mix(col, u.line.rgb, max(cover(dVert - 0.95, creaseA) * vertMask, cover(dHoriz - 0.95, creaseA) * horizMask));

            if (dSproutFace < 4.0) {
                float faceColVis = smoothstep(-0.08, 0.20, vF.z);
                float3 faceFill = (pat < 6) ? u.fur2.rgb : col;
                col = mix(col, u.line.rgb, cover(dSproutFace - 1.90 * spHs, aa) * faceColVis);
                col = mix(col, faceFill, cover(dSproutFace + 0.05, aa) * faceColVis);
            }
            col = mix(u.line.rgb, col, cover(dClover + 1.90, aa));
        }

        if ((part == 0 || part == 1 || part == 5) && pat < 6 && n >= 2) {
            float3 tBot = 0.5 * (pr[0].a.xyz + pr[0].b.xyz);
            float3 tTop = 0.5 * (pr[1].a.xyz + pr[1].b.xyz);
            float3 tC = 0.5 * (tBot + tTop);
            float3 tLv = pr[1].b.xyz - pr[1].a.xyz, tUv = tTop - tBot;
            if (length(tLv) > 0.5 && length(tUv) > 0.5) {
                float3 tL = normalize(tLv), tU = normalize(tUv);
                float3 tF = normalize(cross(tL, tU));
                tU = normalize(cross(tF, tL));
                float3 trel = float3(p, best) - tC;
                float tf = dot(trel, tF);
                float frontVis = smoothstep(1.5, 4.5, tf);
                if (frontVis > 0.01) {
                    float2 dpT2 = p - tC.xy;
                    float tx = dot(trel, tL), ty = dot(trel, tU);
                    if (abs(tF.z) > 0.25) {
                        float3 pFlat = float3(dpT2, -dot(dpT2, tF.xy) / tF.z);
                        float bFlat = smoothstep(0.25, 0.50, abs(tF.z));
                        tx = mix(tx, dot(pFlat, tL), bFlat);
                        ty = mix(ty, dot(pFlat, tU), bFlat);
                    }
                    float3 seamCol = mix(u.fur.rgb, u.line.rgb, 0.44);
                    float sa = max(aa * 0.90, 0.25);
                    float dCenter = sdBox2(float2(tx, ty + 2.2), float2(0.24, 16.0)) - 0.10;
                    float dOuterV = sdBox2(float2(abs(tx) - 9.4, ty - 3.6), float2(0.24, 8.6)) - 0.10;
                    float dStepH  = sdBox2(float2(abs(tx) - 6.6, ty + 4.8), float2(3.0, 0.24)) - 0.10;
                    float dInnerV = sdBox2(float2(abs(tx) - 3.8, ty + 11.2), float2(0.24, 6.6)) - 0.10;
                    col = mix(col, seamCol, cover(min(min(dCenter, dOuterV), min(dStepH, dInnerV)), sa) * frontVis * 0.90);

                    float sx = tx, sy = ty - 1.4, ax = abs(sx);
                    float dTop  = dot(float2(ax, sy - 5.15), normalize(float2(0.22, 1.0)));
                    float dSide = ax - 5.35;
                    float dBot  = dot(float2(ax, -sy - 5.15), normalize(float2(0.84, 1.0)));
                    float dShield = smax(smax(dTop, dSide, 0.25), dBot, 0.25);
                    col = mix(col, seamCol, cover(dShield - 0.65, sa) * frontVis);
                    col = mix(col, u.fur2.rgb, cover(dShield + 0.12, sa) * frontVis);

                    if (dShield < 0.0) {
                        float dLockOuter   = sdBox2(float2(sx, sy - 0.15), float2(1.70, 2.38)) - 0.25;
                        float dShackleHole = sdBox2(float2(sx, sy - 1.38), float2(1.08, 0.56)) - 0.14;
                        float dBodyHole    = sdBox2(float2(sx, sy + 1.02), float2(1.08, 0.76)) - 0.14;
                        float dKeyPin      = sdBox2(float2(sx, sy + 1.02), float2(0.18, 0.42)) - 0.10;
                        float3 lockGreen = mix(u.fur.rgb, u.line.rgb, 0.08);
                        float3 lockFill  = mix(u.fur2.rgb, u.fur.rgb, 0.24);
                        col = mix(col, lockGreen, cover(dLockOuter, sa) * frontVis);
                        col = mix(col, u.fur2.rgb, cover(dShackleHole, sa) * frontVis);
                        col = mix(col, lockFill, cover(dBodyHole, sa) * frontVis);
                        col = mix(col, lockGreen, cover(dKeyPin, sa) * frontVis);
                    }
                }
            }
        }

        if ((part == 0 || part == 3 || part == 4 || part == 5 || part == 6 || part == 7) && n >= 2) {
            float2 tBot2 = 0.5 * (pr[0].a.xy + pr[0].b.xy);
            float2 tTop2 = 0.5 * (pr[1].a.xy + pr[1].b.xy);
            float2 tUv2 = tTop2 - tBot2;
            if (length(tUv2) > 0.5) {
                float2 tU2 = normalize(tUv2);
                float armCutY = dot(p - 0.5 * (tBot2 + tTop2), tU2);
                float dEdge = abs(dBody + 0.95) - 0.95;
                float tipD = length(float2(dBody + 0.95, max(armCutY - 3.8, 0.0))) - 0.95;
                float dBodyLine = (armCutY > 3.8) ? tipD : dEdge;
                bool isBodyOrLeg = (part == 0 || part == 5 || part == 6 || (part == 7 && abs(w.info.w) <= 0.5));
                if ((isBodyOrLeg || D < -1.2) && dBody > -2.4 && dBody < 1.5 && armCutY < 5.4) {
                    col = mix(col, u.line.rgb, cover(dBodyLine, aa));
                }
            }
        }
        if (part == 9 && w.info.w > 1.5) {
            float2 dpT = p - w.a.xy;
            float2 qT = float2(dpT.x * 0.961 - dpT.y * 0.276, dpT.x * 0.276 + dpT.y * 0.961);
            float dCross = min(abs(qT.x), abs(qT.y)) - 0.34;
            col = mix(col, mix(u.fur.rgb, u.line.rgb, 0.38), cover(dCross, max(aa * 0.85, 0.22)) * 0.92);
            col = mix(u.line.rgb, col, cover(dTuft + 1.25, aa));
        }
    } else {
        // Gently darker towards the ground, which gives light coats some volume
        col *= mix(float3(.945, .925, .90), float3(1), smoothstep(-3.0, -.6, (p.y - u.headC.y) / u.headC.w));

        // Soft crease where the head or a leg overlaps the body
        if (!isHead && part != 8 && part < 10 && headZ > best && dh > 0) col = mix(col, u.line.rgb, cover(abs(dh - .5) - .3, aa) * .85 * smoothstep(.12, .4, vF.z) * smoothstep(-.35, .75, dot(normalize(p - u.headC.xy), normalize(float2(-vF.x, -.45)))));
        if (part < 8 && !isHead && legZ + 2 > best && dl < 2) col = mix(col, u.line.rgb, cover(abs(dl - .4) - .25, aa) * .55);
    }

    // Face
    if (isHead && hh > 0 && f > 0) {
        float es = (u.p3.z == 5 ? .215 : .245) * u.p2.w, ex = u.p3.z == 5 ? .62 : .43, ey = u.p3.z == 5 ? -.08 : .03;
        float2 e = u.p3.z == 5 ? float2(l - (l >= 0 ? ex : -ex), uu - ey) / es : float2(abs(l) - ex, uu - ey) / es;
        float fw = max(aa / u.headC.w / es * 1.1 / max(.3, abs(f)), .02);
        if (abs(l) < (u.p3.z == 5 ? 1.45 : 1.0)) {
            int mode = int(u.p1.z); float open = u.p1.w;
            if (mode == 0 && open < .25) mode = 2;
            if (mode == 0) {
                float2 g = float2(e.x, e.y / mix(.4, 1.0, open)); float r = length(g);
                col = mix(col, u.eye.rgb, cover(r - 1, fw));
                col = mix(col, u.pupil.rgb, cover(r - u.p3.y, fw));
                if (u.p3.z == 5) {
                    col = mix(col, float3(1), cover(length(g - float2(.28, .08)) - .34, fw));
                    col = mix(col, float3(1), cover(length(g - float2(-.30, -.34)) - .16, fw));
                } else {
                    float gl = u.p3.y > .8 ? .24 : .15;
                    col = mix(col, float3(1), cover(length(g - float2(-.24, .30)) - gl, fw));
                }
            } else if (mode == 3) {
                float r = length(e), a = atan2(e.y, e.x) / 6.28318 * (l > 0 ? 1 : -1);
                float sp = abs(fract(r * 2.1 - a - u.view.w * 1.5) - .5) * 2;
                col = mix(col, u.eye.rgb, cover(r - 1.05, fw) * smoothstep(.35, .6, sp));
            } else {
                float sg = mode == 1 ? 1 : -1; float2 g = float2(e.x, (e.y * sg + .45));
                float arc = max(abs(length(g) - 1) - .17, -(g.y - .25));
                float3 ec = dot(abs(u.eye.rgb - u.fur.rgb), float3(1)) > .5 && u.p3.y < .8 ? u.eye.rgb : u.pupil.rgb;
                if (dot(abs(ec - u.fur.rgb), float3(1)) < .3) ec = u.eye.rgb;
                col = mix(col, ec, cover(arc, fw));
            }
        }
        float fa = aa / u.headC.w * 1.2;
        if (u.p3.z == 5) {
            float2 br = float2(abs(l) - .64, uu - .24);
            col = mix(col, mix(u.eye.rgb, float3(.28), .22), cover(length(max(abs(br) - float2(.042, .0), float2(0.0))) - .024, fa));
            if (u.p2.x <= .03) {
                float2 sm = float2(l, uu + .25);
                float smArc = max(abs(length(sm) - .112) - .025, sm.y - .01);
                float caps = min(length(sm - float2(.112, .01)), length(sm - float2(-.112, .01))) - .025;
                col = mix(col, u.eye.rgb, cover(min(smArc, caps), fa));
            }
        }
        if (u.p2.x > .03) {                                                     // open mouth
            float k = u.p2.x; float2 g = float2(l, uu + (u.p3.z == 5 ? .36 : .42));
            float mth = max(length(g / float2(.20, .30 * k)) - 1, (g.y - .12 * k) / .2) * .2;
            col = mix(col, float3(.66, .13, .18), cover(mth, fa));
            col = mix(col, float3(.95, .50, .52), cover(max(mth, (length((g + float2(0, .22 * k)) / float2(.13, .12)) - 1) * .12), fa));
            float tooth = max(abs(abs(l) - .09) - .035 * clamp((g.y + .02) / (.12 * k) , 0.0, 1.0), -g.y - .02);
            col = mix(col, float3(1), cover(max(tooth, mth), fa) * step(.4, k));
        }
        if (u.p2.y >= 0) {                                                      // loading spinner on the forehead
            float2 g = float2(l, uu - (u.p3.z == 5 ? .45 : .52)); float r = length(g), a = atan2(g.x, g.y) / 6.28318;
            float cell = floor(a * 8 + .5), ca = cell / 8 * 6.28318; float2 c = float2(sin(ca), cos(ca)) * .155;
            float on = fract(cell / 8 - u.p2.y);
            float3 sc = dot(u.fur.rgb, float3(.33)) > .5 ? float3(.1) : float3(1);
            col = mix(col, sc, cover(length(g - c) - .036, fa) * mix(.15, 1.0, on * on) * step(r, .3));
        }
    }
    if ((u.p2.z > 0 || u.p3.z == 1 || u.p3.z == 4) && isHead && vF.z > -.25) { // nose, sits on the muzzle tip
        float reach = u.p3.z == 1 ? 1.34 : (u.p3.z == 4 ? 1.36 : (u.p3.z == 3 ? 1.12 : .97));
        float2 c = u.headC.xy + (vF.xy * reach - vU.xy * (reach > 1.05 ? .24 : .26)) * u.headC.w;
        float2 g = (p - c) / u.headC.w; float3 nc = reach > 1.05 ? float3(.1, .07, .07) : float3(.93, .50, .55);
        float w2 = (reach > 1.05 ? .15 : .085) * max(.55, abs(vF.z)), h2 = reach > 1.05 ? .11 : .06;
        col = mix(col, nc, cover((length(g / float2(w2, h2)) - 1) * h2, aa / u.headC.w));
    }

    if (u.p3.z == 5) {
        float inkW = (part == 9) ? ((w.info.w > 1.5) ? 1.25 : 1.55) : 1.90;
        col = mix(u.line.rgb, col, cover(D + inkW, aa));
    }
    float inside = cover(D, aa), ow = u.p1.y, rim = cover(D - ow, aa);
    float shadow = u.p3.x * (.85 * smoothstep(9.0, -12.0, S) + .75 * smoothstep(8.0, -5.0, contact));
    float halo = .10 * smoothstep(ow + 3.5, ow, D);                             // keeps the white edge readable on white pages
    float4 c = float4(0, 0, 0, max(shadow, halo));
    c = c * (1 - rim) + float4(u.outline.rgb, 1) * rim;
    c = c * (1 - inside) + float4(col, 1) * inside;
    return c;
}
// Coat markings have hard edges, so pixels where the colour changes are drawn from four samples.
fragment float4 fs(V in [[stage_in]], constant U &u [[buffer(0)]], constant Prim *pr [[buffer(1)]]) {
    float4 c = shade(in.pos.xy, u, pr); float4 e = fwidth(c);
    if (max(max(e.x, e.y), max(e.z, e.w)) < .04) return c;
    return (shade(in.pos.xy + float2(-.125, -.375), u, pr) + shade(in.pos.xy + float2(.375, -.125), u, pr) + shade(in.pos.xy + float2(-.375, .125), u, pr) + shade(in.pos.xy + float2(.125, .375), u, pr)) * .25;
}
"""

final class Renderer {
    static let shared = Renderer()
    let device: MTLDevice
    private let queue: MTLCommandQueue
    private let pipe: MTLRenderPipelineState

    private init() {
        guard let d = MTLCreateSystemDefaultDevice(), let q = d.makeCommandQueue() else { fatalError("Metal is not available on this Mac") }
        device = d; queue = q
        do {
            let lib = try d.makeLibrary(source: shaderSource, options: nil)
            let pd = MTLRenderPipelineDescriptor()
            pd.vertexFunction = lib.makeFunction(name: "vs"); pd.fragmentFunction = lib.makeFunction(name: "fs")
            pd.colorAttachments[0].pixelFormat = .bgra8Unorm
            pipe = try d.makeRenderPipelineState(descriptor: pd)
        } catch { fatalError("Shader: \(error)") }
    }

    private func encode(_ f: RigFrame, to tex: MTLTexture, scale: Float, offset: V2 = V2()) -> MTLCommandBuffer? {
        guard let cb = queue.makeCommandBuffer() else { return nil }
        let rp = MTLRenderPassDescriptor()
        rp.colorAttachments[0].texture = tex; rp.colorAttachments[0].loadAction = .clear; rp.colorAttachments[0].storeAction = .store
        guard let e = cb.makeRenderCommandEncoder(descriptor: rp) else { return nil }
        var u = f.u, prims = f.prims
        u.view.x = scale; u.view.y = Float(tex.height)
        if offset != V2() {
            for i in prims.indices {
                prims[i].a.x -= offset.x; prims[i].a.y -= offset.y; prims[i].b.x -= offset.x; prims[i].b.y -= offset.y
                prims[i].sh -= SIMD4(offset.x, offset.y, offset.x, offset.y)
            }
            u.headC.x -= offset.x; u.headC.y -= offset.y
        }
        e.setRenderPipelineState(pipe)
        e.setFragmentBytes(&u, length: MemoryLayout<Uniforms>.stride, index: 0)
        let buf = device.makeBuffer(bytes: prims, length: MemoryLayout<Prim>.stride * prims.count, options: .storageModeShared)
        e.setFragmentBuffer(buf, offset: 0, index: 1)
        e.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: 3)
        e.endEncoding()
        return cb
    }

    func draw(_ f: RigFrame, in layer: CAMetalLayer) {
        guard layer.drawableSize.width > 1, let dr = layer.nextDrawable(),
              let cb = encode(f, to: dr.texture, scale: Float(layer.drawableSize.width) / canvasW) else { return }
        cb.present(dr); cb.commit()
    }

    /// Still picture. `crop` is in canvas units (origin bottom left).
    func image(_ f: RigFrame, crop: CGRect, scale: CGFloat) -> CGImage? {
        let w = Int(crop.width * scale), h = Int(crop.height * scale)
        let td = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm, width: w, height: h, mipmapped: false)
        td.usage = [.renderTarget, .shaderRead]
        td.storageMode = device.hasUnifiedMemory ? .shared : .managed
        guard let tex = device.makeTexture(descriptor: td), let cb = encode(f, to: tex, scale: Float(scale), offset: V2(Float(crop.minX), Float(crop.minY))) else { return nil }
        if td.storageMode == .managed, let b = cb.makeBlitCommandEncoder() { b.synchronize(resource: tex); b.endEncoding() }
        cb.commit(); cb.waitUntilCompleted()
        var data = [UInt8](repeating: 0, count: w * h * 4)
        tex.getBytes(&data, bytesPerRow: w * 4, from: MTLRegionMake2D(0, 0, w, h), mipmapLevel: 0)
        guard let p = CGDataProvider(data: Data(data) as CFData) else { return nil }
        return CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                       bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue), provider: p, decode: nil, shouldInterpolate: true, intent: .defaultIntent)
    }
}
