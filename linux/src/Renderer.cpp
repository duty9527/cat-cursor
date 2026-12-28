#include "Renderer.hpp"

#include <QCoreApplication>
#include <QDebug>
#include <QOffscreenSurface>
#include <QOpenGLExtraFunctions>
#include <QSurfaceFormat>
#include <cstring>

namespace cat {

static QString glslHeader(bool es) {
    return es ? "#version 300 es\nprecision highp float;\nprecision highp int;\n"
              : "#version 330 core\n";
}

static const char* CAT_VS = R"GLSL(
void main() {
    vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

static const char* CAT_FS = R"GLSL(
struct Prim {
    vec4 a;
    vec4 b;
    vec4 sh;
    vec4 up;
    vec4 info;
};

layout(std140) uniform CatUniforms {
    vec4 view;
    vec4 headC, headF, headL, headU;
    vec4 fur, fur2, eye, pupil, outline;
    vec4 lineC, inner, acc;
    vec4 p1, p2, p3;
} u;

layout(std140) uniform CatPrims {
    Prim pr[100];
};

uniform vec2 u_vpOrigin;
uniform float u_alpha;
out vec4 fragColor;

float cross2(vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; }

float cone(vec2 p, vec2 a, vec2 b, float ra, float rb) {
    vec2 ba = b - a;
    float l2 = dot(ba, ba), dr = ra - rb;
    if (l2 <= dr * dr + 1e-4) return min(length(p - a) - ra, length(p - b) - rb);
    float l = sqrt(l2);
    vec2 d = ba / l, q = p - a;
    vec2 w = vec2(abs(cross2(d, q)), dot(d, q));
    float s = dr / l, c = sqrt(max(0.0, 1.0 - s * s)), k = dot(w, vec2(-s, c));
    if (k < 0.0) return length(w) - ra;
    if (k > c * l) return length(w - vec2(0.0, l)) - rb;
    return dot(w, vec2(c, s)) - ra;
}

float smin(float a, float b, float k) {
    if (k < 0.01) return min(a, b);
    float h = max(k - abs(a - b), 0.0) / k;
    return min(a, b) - h * h * k * 0.25;
}

float smax(float a, float b, float k) { return -smin(-a, -b, k); }

float cover(float d, float aa) { return clamp(0.5 - d / aa, 0.0, 1.0); }
float hash21(vec2 p) { return fract(sin(dot(p, vec2(41.3, 289.1))) * 43758.5); }
float sdBox2(vec2 p, vec2 b) {
    vec2 q = abs(p) - b;
    return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0);
}

// Silky-smooth plump 4-leaf clover head SDF (8 round bubbly circular petals with soft smooth fillets!)
float sdCloverHead(vec2 p, float sc) {
    vec2 ap = vec2(abs(p.x), p.y) / max(sc, 1e-3);
    float dTop   = length(ap - vec2(15.0,  23.6)) - 19.4;
    float dUpS   = length(ap - vec2(27.8,  12.0)) - 18.0;
    float dLoS   = length(ap - vec2(27.0,  -9.6)) - 17.2;
    float dBot   = length(ap - vec2(13.0, -21.6)) - 16.5;
    float dCore  = length(ap / vec2(1.06, 1.0)) - 31.2;
    // Gentle smooth fillets (k=0.85) preserve all 8 round circular petal arcs while keeping every dimple silky smooth!
    float dUpperLeaf = smin(dTop, dUpS, 0.85);
    float dLowerLeaf = smin(dLoS, dBot, 0.85);
    float dSide      = smin(dUpperLeaf, dLowerLeaf, 0.65);
    float dTopL = length(vec2(p.x / max(sc, 1e-3) + 15.0, ap.y - 23.6)) - 19.4;
    float dBotL = length(vec2(p.x / max(sc, 1e-3) + 13.0, ap.y + 21.6)) - 16.5;
    float dTopPair = smin(dTop, dTopL, 0.65);
    float dBotPair = smin(dBot, dBotL, 0.65);
    return min(min(dSide, min(dTopPair, dBotPair)), dCore) * sc;
}

// Smooth C-infinity organic baby-cheek white face SDF (soft forehead arch + plump cheeks + curved baby chin)
float sdSproutFace(vec2 p, float s) {
    float rx = 29.8 * s;
    float tTop = smoothstep(-5.0 * s, 5.0 * s, p.y);
    float ry = mix(22.4, 20.6, tTop) * s;
    float pw = mix(2.12, 2.75, tTop);
    vec2 q = max(abs(p) / vec2(rx, ry), vec2(1e-4));
    float v = pow(pow(q.x, pw) + pow(q.y, pw), 1.0 / pw);
    vec2 grad = pow(q, vec2(pw - 1.0)) / vec2(rx, ry);
    float gLen = length(grad) * pow(max(v, 1e-4), 1.0 - pw);
    return (v - 1.0) / max(gLen, 1e-4);
}

// True plump heart-leaf four-leaf clover (🍀) tail tip SDF: 4 fat cute heart-shaped leaves meeting cleanly at the center!
float sdMiniClover(vec2 p, float rad) {
    // Gentle 16-deg tilt to follow the curved tail stem
    vec2 q = vec2(p.x * 0.961 - p.y * 0.276, p.x * 0.276 + p.y * 0.961);
    vec2 ap = abs(q) / max(rad, 1e-3);
    // Plump classic heart leaf in each quadrant (zero waist pinch, gentle cute heart tip notch, clear 4-leaf clefts!)
    float dLobeA = length(ap - vec2(0.24, 0.50)) - 0.40;
    float dLobeB = length(ap - vec2(0.50, 0.24)) - 0.40;
    float dHeart = smin(dLobeA, dLobeB, 0.08);
    float dBase  = cone(ap, vec2(0.0, 0.0), vec2(0.36, 0.36), 0.33, 0.42);
    return smin(dHeart, dBase, 0.08) * rad;
}

vec4 shade(vec2 at) {
    float s = u.view.x, aa = 1.3 / s;
    vec2 p = (at - u_vpOrigin) / s;
    int n = int(u.view.z);
    float D = 1e3, best = -1e4, nearest = 1e3, S = 1e3, dh = 1e3, headZ = -1e4, dl = 1e3, legZ = -1e4;
    float dEar = 1e3, dEar2 = 1e3, contact = 1e3;
    float dBody = 1e3, dClover = 1e3, dTuft = 1e3;
    int win = 0, nearIdx = 0;
    float wt = 0.0, nt = 0.0;
    vec3 nrm = vec3(0.0, 0.0, 1.0);

    // Precompute Sprout 3D-oriented head frame in screen space for exact analytic 4-leaf clover head
    vec3 vF = u.headF.xyz, vL = u.headL.xyz, vU = u.headU.xyz;
    float spHs = max(u.headC.w / 22.0, 0.1);
    float spMane = (u.p3.z == 5.0 && u.p3.w > 0.1) ? u.p3.w : 1.0;
    vec2 spU2 = (length(vU.xy) > 1e-3) ? normalize(vU.xy) : vec2(0.0, 1.0);
    vec2 spL2 = vec2(spU2.y, -spU2.x);
    float spFx = mix(0.64, 1.0, abs(vF.z));
    vec2 spCloverP = vec2(0.0);
    if (u.p3.z == 5.0) {
        vec2 dpH = p - u.headC.xy;
        float sxH = dot(dpH, spL2), syH = dot(dpH, spU2);
        spCloverP = vec2(sxH / spFx, syH);
        dClover = sdCloverHead(spCloverP, spHs * spMane) * sqrt(spFx);
    }

    for (int i = 0; i < 100; ++i) {
        if (i >= n) break;
        Prim q = pr[i];
        int part = int(q.info.x);
        float d = cone(p, q.a.xy, q.b.xy, q.a.w, q.b.w);
        if (u.p3.z == 5.0) {
            if (part == 2) d = dClover;
            else if (part == 9 && q.info.w > 1.5) {
                d = sdMiniClover(p - q.a.xy, q.a.w);
                dTuft = d;
            }
        }
        D = smin(D, d, q.up.w);
        vec2 ba = q.b.xy - q.a.xy;
        float t = clamp(dot(p - q.a.xy, ba) / max(dot(ba, ba), 1e-3), 0.0, 1.0);
        float r = mix(q.a.w, q.b.w, t), z = mix(q.a.z, q.b.z, t);
        if (d < nearest) { nearest = d; nearIdx = i; nt = t; }
        if (d < 0.0) {
            vec2 off = p - mix(q.a.xy, q.b.xy, t);
            float h = (u.p3.z == 5.0 && part == 2)
                ? sqrt(max(1.0 - clamp(dot(spCloverP / (45.0 * spHs * spMane), spCloverP / (45.0 * spHs * spMane)), 0.0, 1.0), 0.0)) * 28.0 * spHs
                : sqrt(max(r * r - dot(off, off), 0.0));
            float zz = z + h;
            if (u.p3.z == 5.0 && part == 2) zz += 12.0; // clover head sits cleanly over neck/shoulders
            if (u.p3.z == 5.0 && part == 9 && q.info.w > 1.5) zz += 8.0; // 4-leaf tail clover sits cleanly over stem tip
            if (zz > best) { best = zz; win = i; wt = t; nrm = vec3(off, h) / max(r, 1e-4); }
        }
        if (part == 2) { if (d < dh) { dh = d; headZ = z; } }
        if ((part == 4 || part == 6) && d > 0.0 && d < dl) { dl = d; legZ = z; }
        if (part == 8) { if (q.info.w > 0.0) dEar = min(dEar, d); else dEar2 = min(dEar2, d); }
        if (u.p3.z == 5.0 && (part == 0 || part == 5 || part == 6 || (part == 7 && abs(q.info.w) <= 0.5))) {
            dBody = smin(dBody, d, q.up.w);
        }
        vec2 gy = vec2(1.0, 2.1);
        float ds = cone(p * gy, q.sh.xy * gy, q.sh.zw * gy, q.a.w * 0.85, q.b.w * 0.85);
        S = smin(S, ds, 6.0);
        if (part == 7) contact = min(contact, ds);
    }
    if (best < -9e3) { win = nearIdx; wt = nt; best = mix(pr[win].a.z, pr[win].b.z, wt); }
    Prim w = pr[win];
    int part = int(w.info.x), pat = int(u.p1.x);
    float T = mix(w.info.y, w.info.z, wt), dorsal = dot(nrm, w.up.xyz);
    vec2 hq = (p - u.headC.xy) / u.headC.w;
    float hh = 1.0 - dot(hq, hq);
    vec3 hv = vec3(hq, sqrt(max(hh, 0.0)));
    float f = dot(hv, vF), l = dot(hv, vL), uu = dot(hv, vU);
    float dSproutFace = 1e3;
    bool isHead = (part == 2 || part == 12);
    if (u.p3.z == 5.0) {
        // Compute organic baby-cheek white face SDF + normalized face coords (l, uu) inside the 4-leaf clover head
        float faceVisF = smoothstep(-0.08, 0.25, vF.z);
        if (faceVisF > 0.01) {
            vec2 dpH = p - u.headC.xy;
            float shiftX = dot(vF.xy, spL2) * 14.0 * spHs;
            float shiftY = dot(vF.xy, spU2) * 10.0 * spHs;
            float faceFx = mix(0.45, 1.0, smoothstep(0.0, 0.85, vF.z));
            vec2 fP = vec2((dot(dpH, spL2) - shiftX) / faceFx, dot(dpH, spU2) - shiftY + 1.4 * spHs);
            dSproutFace = max(sdSproutFace(fP, spHs) * faceFx, dClover + 3.0 * spHs);
            l = fP.x / (22.0 * spHs);
            uu = fP.y / (22.0 * spHs);
            f = vF.z;
            hh = (part == 2 && dSproutFace < 0.0) ? 1.0 : -1.0;
        } else {
            hh = -1.0;
            f = -1.0;
        }
        isHead = (part == 2 && dSproutFace < 0.0);
    }

    vec3 col = u.fur.rgb;
    float m = 0.0;
    if (part <= 9 || part == 12) {
        if (pat == 1) {
            float wv = 0.04 * sin(dorsal * 5.0);
            if (part == 0 || part == 1) {
                float b = abs(fract((T + (part == 1 ? 0.1 : 0.0) + wv) * 3.4) - 0.5) * 2.0;
                m = smoothstep(0.0, 0.12, b - mix(1.02, 0.60, clamp(dorsal * 0.75 + 0.55, 0.0, 1.0)));
            } else if (part == 9) {
                float b = abs(fract(T * 5.5) - 0.5) * 2.0;
                m = smoothstep(0.0, 0.15, b - 0.5);
            } else if (part >= 3 && part <= 6) {
                float b = abs(fract(T * 4.0 + 0.2) - 0.5) * 2.0;
                m = smoothstep(0.0, 0.15, b - 0.72) * step(0.2, T);
            } else if (part == 2 && hh > 0.0) {
                for (int k = -1; k <= 1; ++k) {
                    float len = (k == 0) ? 0.30 : 0.42;
                    m = max(m, (1.0 - smoothstep(0.03, 0.065, abs(l - float(k) * 0.2))) * smoothstep(len, len + 0.08, uu));
                }
                if (abs(l) > 0.72) m = max(m, 1.0 - smoothstep(0.03, 0.06, min(abs(uu - 0.02), abs(uu + 0.24))));
            }
        } else if (pat == 2) {
            if (part == 0) m = smoothstep(0.12, 0.2, -dorsal - 0.1);
            if (part == 1) m = smoothstep(0.0, 0.1, -dorsal - 0.15);
            if (part == 7) m = 1.0;
            if (part == 4 || part == 6) m = smoothstep(0.72, 0.76, T);
            if (part == 9) m = smoothstep(0.74, 0.76, T);
            if (part == 2 && hh > 0.0 && f > 0.0) {
                m = max(smoothstep(0.0, 0.06, 0.50 - length(vec2(l * 0.95, uu + 0.52))),
                        smoothstep(0.0, 0.03, 0.10 - abs(l) - max(0.0, uu) * 0.12) * step(uu, 0.7) * step(-0.5, uu) * (u.p3.z == 1.0 ? 0.0 : 1.0));
            }
            if (part == 12) m = step(dorsal, 0.25);
        } else if (pat == 3) {
            if (part == 0) m = step(0.42, sin(T * 6.5 + 1.2) * 0.7 + dorsal * 0.75);
            if (part == 2 && hh > 0.0) m = step(0.0, l * 1.1 + uu * 0.55 - 0.28 + 0.06 * sin(uu * 9.0));
            if (part == 8) m = w.info.w > 0.0 ? 1.0 : 0.0;
            if (part == 9) m = step(0.35, T);
            if (part == 5) m = step(T, 0.3);
            if (u.p3.z == 4.0 && part == 8) m = 1.0;
        } else if (pat == 4) {
            if (part >= 7 && part <= 9) m = 1.0;
            if (part == 4 || part == 6) m = smoothstep(0.45, 1.0, T);
            if (part == 2 && hh > 0.0) m = 1.0 - smoothstep(0.45, 0.95, length(vec2(l, uu + 0.22)) + (f < 0.0 ? 1.0 : 0.0));
            if (part == 12) m = 1.0;
        } else if (pat == 5) {
            vec2 g = (part == 2) ? vec2(l, uu) * 2.6 + 7.0 : vec2(T * 4.0 + float(part) * 3.1, dorsal * 2.1 + 9.0);
            vec2 c = floor(g), o = fract(g) - 0.5;
            float r = hash21(c);
            m = r > 0.3 ? 1.0 - smoothstep(0.2, 0.28, length(o - (r - 0.5) * 0.3)) : 0.0;
            if (part == 2 && f > 0.3 && uu < 0.25) m = 0.0;
            if (part == 7) m = 0.0;
        } else if (pat >= 6) {
            if (part <= 1 || (part >= 3 && part <= 7)) m = 1.0;
            if (part == 2 && hh > 0.0 && f > 0.0) {
                float se = aa / u.headC.w;
                if (pat == 6) m = cover(max(abs(uu - 0.03) - 0.27 + 0.10 * abs(l) - 0.05 * smoothstep(0.12, 0.0, abs(l)), abs(l) - 0.93), se * 1.5);
                else m = 1.0 - cover(length(vec2(l * 0.92, uu + 0.62)) - 0.46, se * 1.5);
            } else if (part == 2 && pat == 7) {
                m = 1.0;
            }
            if (part == 2 && pat == 6 && hh > 0.0 && f <= 0.0) m = 1.0 - smoothstep(0.08, 0.12, abs(uu - 0.03));
            if (part == 8 && pat == 7) m = 1.0;
        }
        col = mix(col, u.fur2.rgb, clamp(m, 0.0, 1.0));
        if (pat >= 6) {
            float ac = (part == 7) ? 1.0 : ((part == 4 || part == 6) ? smoothstep(0.70, 0.74, T) : (part == 0 ? 1.0 - smoothstep(0.055, 0.075, abs(T - 0.30)) : 0.0));
            col = mix(col, u.acc.rgb, ac);
        }
        if (u.p3.z == 1.0 && part == 7 && pat < 6) col = u.inner.rgb;
        if (u.p3.z == 3.0 && part == 12) col = u.fur2.rgb;
        if (u.p3.z == 5.0 && pat < 6) {
            // Crisp flat-cut white mittens and laser-flat horizontal white shoes (head clover vs white face handled below)
            if (part == 4 || (part == 7 && abs(w.info.w) > 0.5)) {
                vec2 hAxis2 = (part == 4 && length(w.a.xy - w.b.xy) > 0.2) ? normalize(w.a.xy - w.b.xy) : vec2(0.0, 1.0);
                vec2 hRef2 = (part == 4) ? w.b.xy : w.a.xy;
                float hhCut = dot(p - hRef2, hAxis2);
                col = mix(col, u.fur2.rgb, cover(hhCut - 1.5, aa));
            } else if (part == 6 || (part == 7 && abs(w.info.w) <= 0.5)) {
                vec2 tU2 = (n >= 2 && length(pr[1].a.xy + pr[1].b.xy - pr[0].a.xy - pr[0].b.xy) > 0.5)
                    ? normalize(0.5 * (pr[1].a.xy + pr[1].b.xy) - 0.5 * (pr[0].a.xy + pr[0].b.xy))
                    : vec2(0.0, 1.0);
                vec2 fRef2 = (part == 6) ? w.b.xy : w.a.xy;
                float shoeH = dot(p - fRef2, tU2);
                col = mix(col, u.fur2.rgb, cover(shoeH - 2.9, aa));
            }
        }
        if (part == 8 && u.p3.z != 4.0 && u.p3.z != 5.0) {
            float d = w.info.w > 0.0 ? dEar : dEar2;
            float low = (u.p3.z == 3.0) ? 1.0 : smoothstep(0.12, 0.5, T);
            col = mix(col, u.inner.rgb, cover(d + 2.9, aa * 2.0) * smoothstep(0.15, 0.4, vF.z) * low);
        }
    } else if (part == 10) {
        col = u.acc.rgb * mix(0.86, 1.0, clamp(nrm.y + 0.7, 0.0, 1.0));
    } else if (part == 11) {
        col = vec3(0.985, 0.98, 0.96) * mix(0.9, 1.0, clamp(nrm.y + 0.8, 0.0, 1.0));
    }
    if (part == 11 && u.p2.z < 5.0 && u.p3.w == 1.0 && u.p3.z != 5.0) {
        col = vec3(0.95, 0.75, 0.25) * mix(0.8, 1.05, clamp(nrm.y + 0.7, 0.0, 1.0));
    }

    if (u.p3.z == 5.0) {
        // Subtle clean tinting so white face/shoes/shield stay crisp pure white
        col *= mix(vec3(0.98, 0.99, 0.97), vec3(1.0), smoothstep(-3.0, -0.4, (p.y - u.headC.y) / u.headC.w));

        // 1) Analytic 4-leaf clover mane + 4 organic curved leaf creases + organic baby-cheek white face (all inside part == 2!)
        if (part == 2) {
            float lx = spCloverP.x / spHs, uy = spCloverP.y / spHs;
            float creaseA = max(aa / spHs, 0.38);
            // Vertical 12-o'clock & 6-o'clock clover leaf divider at lx = 0
            float dVert = abs(lx);
            // Smooth upward-curving 3-o'clock & 9-o'clock horizontal leaf dividers landing squarely in the circular side notches
            float dxSide = max(abs(lx) - 24.0, 0.0);
            float hCurve = -1.6 + dxSide * dxSide * 0.0085;
            float dHoriz = abs(uy - hCurve);
            float vertMask = smoothstep(4.0, 12.0, abs(uy));
            float horizMask = smoothstep(14.0, 22.0, abs(lx));
            // Soft darker-green inner crease shadow (matches ref_full & ref_shield!)
            vec3 shadeGreen = mix(col, u.lineC.rgb, 0.22);
            float shV = smoothstep(6.5, 0.5, lx) * smoothstep(-0.5, 0.8, lx) * vertMask;
            float shH = smoothstep(-6.5, -0.5, uy - hCurve) * smoothstep(0.5, -0.8, uy - hCurve) * horizMask;
            col = mix(col, shadeGreen, max(shV, shH) * 0.88);
            // Crisp smooth dark-ink clover leaf creases
            float inkV = cover(dVert - 0.95, creaseA) * vertMask;
            float inkH = cover(dHoriz - 0.95, creaseA) * horizMask;
            col = mix(col, u.lineC.rgb, max(inkV, inkH));

            // Organic baby-cheek white face + uniform silky dark outline right on top of the clover mane!
            if (dSproutFace < 4.0) {
                float faceColVis = smoothstep(-0.08, 0.20, vF.z);
                vec3 faceFill = (pat < 6) ? u.fur2.rgb : col;
                // Thick uniform dark cartoon outline around the white face
                col = mix(col, u.lineC.rgb, cover(dSproutFace - 1.90 * spHs, aa) * faceColVis);
                // Pure white face interior
                col = mix(col, faceFill, cover(dSproutFace + 0.05, aa) * faceColVis);
            }
            // Uniform silky-smooth dark ink outline around the ENTIRE 4-leaf clover head (including across the chin & shoulders!)
            col = mix(u.lineC.rgb, col, cover(dClover + 1.90, aa));
        }

        // 2) Exact softly-rounded white heraldic chest shield + green padlock (锁) + tech-suit seams on front torso
        if ((part == 0 || part == 1 || part == 5) && pat < 6 && n >= 2) {
            vec3 tBot = 0.5 * (pr[0].a.xyz + pr[0].b.xyz);
            vec3 tTop = 0.5 * (pr[1].a.xyz + pr[1].b.xyz);
            vec3 tC = 0.5 * (tBot + tTop);
            vec3 tLv = pr[1].b.xyz - pr[1].a.xyz;
            vec3 tUv = tTop - tBot;
            if (length(tLv) > 0.5 && length(tUv) > 0.5) {
                vec3 tL = normalize(tLv);
                vec3 tU = normalize(tUv);
                vec3 tF = normalize(cross(tL, tU));
                tU = normalize(cross(tF, tL));
                vec3 trel = vec3(p, best) - tC;
                float tf = dot(trel, tF);
                float frontVis = smoothstep(1.5, 4.5, tf);
                if (frontVis > 0.01) {
                    // Project onto the flat front chest plane (zero cylinder-intersection Z-ripple on shield & seams!)
                    vec2 dpT2 = p - tC.xy;
                    float tx = dot(trel, tL), ty = dot(trel, tU);
                    if (abs(tF.z) > 0.25) {
                        vec3 pFlat = vec3(dpT2, -dot(dpT2, tF.xy) / tF.z);
                        float bFlat = smoothstep(0.25, 0.50, abs(tF.z));
                        tx = mix(tx, dot(pFlat, tL), bFlat);
                        ty = mix(ty, dot(pFlat, tU), bFlat);
                    }
                    vec3 seamCol = mix(u.fur.rgb, u.lineC.rgb, 0.44);
                    float sa = max(aa * 0.90, 0.25);
                    // Tech-suit panel lines: center vertical seam + stepped outer chest seams going to inner legs
                    float dCenter = sdBox2(vec2(tx, ty + 2.2), vec2(0.24, 16.0)) - 0.10;
                    float dOuterV = sdBox2(vec2(abs(tx) - 9.4, ty - 3.6), vec2(0.24, 8.6)) - 0.10;
                    float dStepH  = sdBox2(vec2(abs(tx) - 6.6, ty + 4.8), vec2(3.0, 0.24)) - 0.10;
                    float dInnerV = sdBox2(vec2(abs(tx) - 3.8, ty + 11.2), vec2(0.24, 6.6)) - 0.10;
                    float dSeams = min(min(dCenter, dOuterV), min(dStepH, dInnerV));
                    col = mix(col, seamCol, cover(dSeams, sa) * frontVis * 0.90);

                    // Razor-clean straight-edged heraldic white chest shield centered cleanly below chin at (tx = 0, ty = +1.4)
                    float sx = tx, sy = ty - 1.4;
                    float ax = abs(sx);
                    float dTop  = dot(vec2(ax, sy - 5.15), normalize(vec2(0.22, 1.0)));
                    float dSide = ax - 5.35;
                    float dBot  = dot(vec2(ax, -sy - 5.15), normalize(vec2(0.84, 1.0)));
                    float dShield = smax(smax(dTop, dSide, 0.25), dBot, 0.25);
                    // Thin smooth dark-green shield border + pure white shield interior
                    col = mix(col, seamCol, cover(dShield - 0.65, sa) * frontVis);
                    col = mix(col, u.fur2.rgb, cover(dShield + 0.12, sa) * frontVis);

                    // Original-accurate SQUARED green padlock (方形锁: 方形锁梁 + 同宽方形锁身 + 居中锁孔) inside white shield!
                    if (dShield < 0.0) {
                        // Tall squared padlock outer silhouette (uniform width, subtle soft 0.25 corner radius)
                        float dLockOuter = sdBox2(vec2(sx, sy - 0.15), vec2(1.70, 2.38)) - 0.25;
                        // Top rectangular white opening inside the squared shackle (方形锁梁中空)
                        float dShackleHole = sdBox2(vec2(sx, sy - 1.38), vec2(1.08, 0.56)) - 0.14;
                        // Subtle light-green square interior inside the lower lock body (方形锁身内底)
                        float dBodyHole = sdBox2(vec2(sx, sy + 1.02), vec2(1.08, 0.76)) - 0.14;
                        // Tiny vertical green keyhole pin in the middle of the lock body (锁孔)
                        float dKeyPin = sdBox2(vec2(sx, sy + 1.02), vec2(0.18, 0.42)) - 0.10;

                        vec3 lockGreen = mix(u.fur.rgb, u.lineC.rgb, 0.08);
                        vec3 lockFill  = mix(u.fur2.rgb, u.fur.rgb, 0.24);
                        col = mix(col, lockGreen, cover(dLockOuter, sa) * frontVis);
                        col = mix(col, u.fur2.rgb, cover(dShackleHole, sa) * frontVis);
                        col = mix(col, lockFill, cover(dBodyHole, sa) * frontVis);
                        col = mix(col, lockGreen, cover(dKeyPin, sa) * frontVis);
                    }
                }
            }
        }

        // 3) Single unbroken straight torso+leg outline: runs cleanly past the tail root AND straight up into the armpit with a smooth round cap!
        if ((part == 0 || part == 3 || part == 4 || part == 5 || part == 6 || part == 7) && n >= 2) {
            vec2 tBot2 = 0.5 * (pr[0].a.xy + pr[0].b.xy);
            vec2 tTop2 = 0.5 * (pr[1].a.xy + pr[1].b.xy);
            vec2 tUv2 = tTop2 - tBot2;
            if (length(tUv2) > 0.5) {
                vec2 tU2 = normalize(tUv2);
                float armCutY = dot(p - 0.5 * (tBot2 + tTop2), tU2);
                float dEdge = abs(dBody + 0.95) - 0.95;
                float tipD = length(vec2(dBody + 0.95, max(armCutY - 3.8, 0.0))) - 0.95;
                float dBodyLine = (armCutY > 3.8) ? tipD : dEdge;
                // Keep complete unbroken dark outline along the entire straight body+leg edge (including across the tail attachment!)
                bool isBodyOrLeg = (part == 0 || part == 5 || part == 6 || (part == 7 && abs(w.info.w) <= 0.5));
                if ((isBodyOrLeg || D < -1.2) && dBody > -2.4 && dBody < 1.5 && armCutY < 5.4) {
                    col = mix(col, u.lineC.rgb, cover(dBodyLine, aa));
                }
            }
        }
        // 4) True 🍀 four-leaf clover tail tip: 4 crisp delicate inner leaf-divider lines meeting at center + clean uniform outline!
        if (part == 9 && w.info.w > 1.5) {
            vec2 dpT = p - w.a.xy;
            vec2 qT = vec2(dpT.x * 0.961 - dpT.y * 0.276, dpT.x * 0.276 + dpT.y * 0.961);
            // 4 clean delicate inner leaf creases running straight from the 4 cardinal clefts to the center of the 🍀
            float dCross = min(abs(qT.x), abs(qT.y)) - 0.34;
            vec3 tailCreaseCol = mix(u.fur.rgb, u.lineC.rgb, 0.38);
            col = mix(col, tailCreaseCol, cover(dCross, max(aa * 0.85, 0.22)) * 0.92);
            col = mix(u.lineC.rgb, col, cover(dTuft + 1.25, aa));
        }
    } else {
        col *= mix(vec3(0.945, 0.925, 0.90), vec3(1.0), smoothstep(-3.0, -0.6, (p.y - u.headC.y) / u.headC.w));

        if (!isHead && part != 8 && part < 10 && headZ > best && dh > 0.0) {
            vec2 dp = p - u.headC.xy;
            vec2 dir1 = length(dp) > 1e-4 ? normalize(dp) : vec2(0.0);
            vec2 dir2 = normalize(vec2(-vF.x, -0.45));
            col = mix(col, u.lineC.rgb, cover(abs(dh - 0.5) - 0.3, aa) * 0.85 * smoothstep(0.12, 0.4, vF.z) * smoothstep(-0.35, 0.75, dot(dir1, dir2)));
        }
        if (part < 8 && !isHead && legZ + 2.0 > best && dl < 2.0) {
            col = mix(col, u.lineC.rgb, cover(abs(dl - 0.4) - 0.25, aa) * 0.55);
        }
    }

    if (isHead && hh > 0.0 && f > 0.0) {
        float es = (u.p3.z == 5.0 ? 0.215 : 0.245) * u.p2.w;
        float ex = (u.p3.z == 5.0) ? 0.62 : 0.43;
        float ey = (u.p3.z == 5.0) ? -0.08 : 0.03;
        vec2 e = (u.p3.z == 5.0)
            ? vec2(l - (l >= 0.0 ? ex : -ex), uu - ey) / es
            : vec2(abs(l) - ex, uu - ey) / es;
        float fw = max(aa / u.headC.w / es * 1.1 / max(0.3, abs(f)), 0.02);
        if (abs(l) < (u.p3.z == 5.0 ? 1.45 : 1.0)) {
            int mode = int(u.p1.z);
            float open = u.p1.w;
            if (mode == 0 && open < 0.25) mode = 2;
            if (mode == 0) {
                vec2 g = vec2(e.x, e.y / mix(0.4, 1.0, open));
                float r = length(g);
                col = mix(col, u.eye.rgb, cover(r - 1.0, fw));
                col = mix(col, u.pupil.rgb, cover(r - u.p3.y, fw));
                if (u.p3.z == 5.0) {
                    // Matches ref_shield: large white highlight on right + small white dot on lower-left
                    col = mix(col, vec3(1.0), cover(length(g - vec2(0.28, 0.08)) - 0.34, fw));
                    col = mix(col, vec3(1.0), cover(length(g - vec2(-0.30, -0.34)) - 0.16, fw));
                } else {
                    float gl = u.p3.y > 0.8 ? 0.24 : 0.15;
                    col = mix(col, vec3(1.0), cover(length(g - vec2(-0.24, 0.30)) - gl, fw));
                }
            } else if (mode == 3) {
                float r = length(e), a = atan(e.y, e.x) / 6.28318 * (l > 0.0 ? 1.0 : -1.0);
                float sp = abs(fract(r * 2.1 - a - u.view.w * 1.5) - 0.5) * 2.0;
                col = mix(col, u.eye.rgb, cover(r - 1.05, fw) * smoothstep(0.35, 0.6, sp));
            } else {
                float sg = (mode == 1) ? 1.0 : -1.0;
                vec2 g = vec2(e.x, e.y * sg + 0.45);
                float arc = max(abs(length(g) - 1.0) - 0.17, -(g.y - 0.25));
                vec3 ec = (dot(abs(u.eye.rgb - u.fur.rgb), vec3(1.0)) > 0.5 && u.p3.y < 0.8) ? u.eye.rgb : u.pupil.rgb;
                if (dot(abs(ec - u.fur.rgb), vec3(1.0)) < 0.3) ec = u.eye.rgb;
                col = mix(col, ec, cover(arc, fw));
            }
        }
        float fa = aa / u.headC.w * 1.2;
        if (u.p3.z == 5.0) {
            // Delicate tiny soft pill eyebrows directly above each eye (exact ref proportions!)
            vec2 br = vec2(abs(l) - 0.64, uu - 0.24);
            float brow = length(max(abs(br) - vec2(0.042, 0.0), 0.0)) - 0.024;
            col = mix(col, mix(u.eye.rgb, vec3(0.28), 0.22), cover(brow, fa));
            // Cute gentle U-shaped smile centered below eyes when mouth is closed
            if (u.p2.x <= 0.03) {
                vec2 sm = vec2(l, uu + 0.25);
                float smArc = max(abs(length(sm) - 0.112) - 0.025, sm.y - 0.01);
                float caps = min(length(sm - vec2(0.112, 0.01)), length(sm - vec2(-0.112, 0.01))) - 0.025;
                col = mix(col, u.eye.rgb, cover(min(smArc, caps), fa));
            }
        }
        if (u.p2.x > 0.03) {
            float k = u.p2.x;
            vec2 g = vec2(l, uu + (u.p3.z == 5.0 ? 0.36 : 0.42));
            float mth = max(length(g / vec2(0.20, 0.30 * k)) - 1.0, (g.y - 0.12 * k) / 0.2) * 0.2;
            col = mix(col, vec3(0.66, 0.13, 0.18), cover(mth, fa));
            col = mix(col, vec3(0.95, 0.50, 0.52), cover(max(mth, (length((g + vec2(0.0, 0.22 * k)) / vec2(0.13, 0.12)) - 1.0) * 0.12), fa));
            float tooth = max(abs(abs(l) - 0.09) - 0.035 * clamp((g.y + 0.02) / (0.12 * k), 0.0, 1.0), -g.y - 0.02);
            col = mix(col, vec3(1.0), cover(max(tooth, mth), fa) * step(0.4, k));
        }
        if (u.p2.y >= 0.0) {
            vec2 g = vec2(l, uu - (u.p3.z == 5.0 ? 0.45 : 0.52));
            float r = length(g), a = atan(g.x, g.y) / 6.28318;
            float cell = floor(a * 8.0 + 0.5), ca = cell / 8.0 * 6.28318;
            vec2 c = vec2(sin(ca), cos(ca)) * 0.155;
            float on = fract(cell / 8.0 - u.p2.y);
            vec3 sc = dot(u.fur.rgb, vec3(0.33)) > 0.5 ? vec3(0.1) : vec3(1.0);
            col = mix(col, sc, cover(length(g - c) - 0.036, fa) * mix(0.15, 1.0, on * on) * step(r, 0.3));
        }
    }

    if ((u.p2.z > 0.0 || u.p3.z == 1.0 || u.p3.z == 4.0) && isHead && vF.z > -0.25) {
        float reach = (u.p3.z == 1.0) ? 1.34 : ((u.p3.z == 4.0) ? 1.36 : ((u.p3.z == 3.0) ? 1.12 : 0.97));
        vec2 c = u.headC.xy + (vF.xy * reach - vU.xy * (reach > 1.05 ? 0.24 : 0.26)) * u.headC.w;
        vec2 g = (p - c) / u.headC.w;
        vec3 nc = reach > 1.05 ? vec3(0.1, 0.07, 0.07) : vec3(0.93, 0.50, 0.55);
        float w2 = (reach > 1.05 ? 0.15 : 0.085) * max(0.55, abs(vF.z));
        float h2 = reach > 1.05 ? 0.11 : 0.06;
        col = mix(col, nc, cover((length(g / vec2(w2, h2)) - 1.0) * h2, aa / u.headC.w));
    }

    if (u.p3.z == 5.0) {
        // Bold smooth dark forest-black cartoon ink contour (refined 1.25 on mini 🍀 tail clover so heart leaves stay crisp!)
        float inkW = (part == 9) ? ((w.info.w > 1.5) ? 1.25 : 1.55) : 1.90;
        col = mix(u.lineC.rgb, col, cover(D + inkW, aa));
    }
    float inside = cover(D, aa), ow = u.p1.y, rim = cover(D - ow, aa);
    float shadow = u.p3.x * (0.85 * smoothstep(9.0, -12.0, S) + 0.75 * smoothstep(8.0, -5.0, contact));
    float halo = 0.10 * smoothstep(ow + 3.5, ow, D);
    vec4 c = vec4(0.0, 0.0, 0.0, max(shadow, halo));
    c = c * (1.0 - rim) + vec4(u.outline.rgb, 1.0) * rim;
    c = c * (1.0 - inside) + vec4(col, 1.0) * inside;
    return c;
}

void main() {
    vec4 c = shade(gl_FragCoord.xy);
    vec4 e = fwidth(c);
    if (max(max(e.x, e.y), max(e.z, e.w)) >= 0.04) {
        c = (shade(gl_FragCoord.xy + vec2(-0.125, -0.375)) +
             shade(gl_FragCoord.xy + vec2(0.375, -0.125)) +
             shade(gl_FragCoord.xy + vec2(-0.375, 0.125)) +
             shade(gl_FragCoord.xy + vec2(0.125, 0.375))) * 0.25;
    }
    fragColor = c * u_alpha;
}
)GLSL";

static const char* SPARK_VS = R"GLSL(
layout(location = 0) in vec4 i_ab;
layout(location = 1) in vec4 i_color;
layout(location = 2) in vec4 i_shape;

uniform vec4 u_view;
out vec2 v_p;
flat out vec4 v_color;
flat out vec4 v_ab;
flat out vec4 v_shape;

void main() {
    vec2 a = i_ab.xy, b = i_ab.zw, d = b - a;
    float l = length(d);
    d = l > 0.001 ? d / l : vec2(1.0, 0.0);
    float r = max(i_shape.x, i_shape.y);
    float pad = (i_shape.z == 0.0) ? r * 4.0 + 3.0 : r * 1.5 + 2.0;
    vec2 c = vec2((gl_VertexID & 1) != 0 ? 1.0 : -1.0, (gl_VertexID & 2) != 0 ? 1.0 : -1.0);
    vec2 p = (c.x > 0.0 ? b : a) + d * c.x * pad + vec2(-d.y, d.x) * c.y * pad;
    gl_Position = vec4((p - u_view.xy) / u_view.zw * 2.0 - 1.0, 0.0, 1.0);
    v_p = p;
    v_color = i_color;
    v_ab = i_ab;
    v_shape = i_shape;
}
)GLSL";

static const char* SPARK_FS = R"GLSL(
in vec2 v_p;
flat in vec4 v_color;
flat in vec4 v_ab;
flat in vec4 v_shape;

uniform float u_alpha;
out vec4 fragColor;

void main() {
    vec2 a = v_ab.xy, b = v_ab.zw, p = v_p;
    float aa = max(length(fwidth(p)) * 0.7, 0.5);
    float r = v_shape.x, A = v_color.a * u_alpha;
    vec3 col = v_color.rgb;
    int kind = int(v_shape.z);

    if (kind == 0) {
        vec2 ba = b - a;
        float t = clamp(dot(p - a, ba) / max(dot(ba, ba), 1e-4), 0.0, 1.0);
        float w = mix(v_shape.x, v_shape.y, t);
        float d = length(p - a - ba * t);
        float edge = clamp(0.5 - (d - w * 1.25 - 0.5) / aa, 0.0, 1.0);
        float glow = 0.34 * exp(-d * d / (w * w * 5.0 + 2.0)) * step(0.05, w);
        float al = max(edge, glow) * A;
        fragColor = vec4(col * al, al);
        return;
    }
    if (kind == 7) {
        vec2 ba = b - a;
        float t = clamp(dot(p - a, ba) / max(dot(ba, ba), 1e-4), 0.0, 1.0);
        float al = clamp(0.5 - (length(p - a - ba * t) - mix(v_shape.x, v_shape.y, t) * 0.55) / aa, 0.0, 1.0) * A;
        fragColor = vec4(al);
        return;
    }

    vec2 q = (p - a) / max(r, 0.01);
    float e = aa / max(r, 0.01);
    float cs = cos(v_shape.w), sn = sin(v_shape.w);
    vec2 g = vec2(q.x * cs + q.y * sn, -q.x * sn + q.y * cs);

    if (kind == 1) {
        float d = length(vec2(q.x * (1.0 + max(0.0, q.y) * 0.55), q.y * (q.y > 0.0 ? 0.78 : 1.0)));
        float al = smoothstep(1.0, 0.72, d) * A;
        fragColor = vec4(mix(col, vec3(1.0, 0.96, 0.72), smoothstep(0.62, 0.1, length(q + vec2(0.0, 0.22)))) * al, al);
        return;
    }
    if (kind == 2) {
        float an = atan(g.y, g.x), s6 = 3.14159265 / 3.0;
        an = abs(fract(an / s6 + 0.5) - 0.5) * s6;
        vec2 h = length(g) * vec2(cos(an), sin(an));
        float d = max(h.y - 0.09, h.x - 1.0);
        vec2 n = h - vec2(0.52, 0.0);
        d = min(d, max(abs(n.y - n.x) - 0.09, max(n.x - 0.26, -n.x)));
        float in1 = clamp(0.5 - d / e, 0.0, 1.0);
        float rim = clamp(0.5 - (d - 0.13) / e, 0.0, 1.0) * 0.85;
        float al = max(in1, rim) * A;
        fragColor = vec4(mix(col, vec3(1.0), in1) * al, al);
        return;
    }
    if (kind == 3) {
        vec2 h = abs(g);
        float d = (sqrt(h.x) + sqrt(h.y)) - 1.0;
        float al = clamp(0.5 - d / (e * 1.5 + 0.02), 0.0, 1.0);
        float glow = 0.25 * exp(-dot(g, g) * 5.0);
        float k = max(al, glow) * A;
        fragColor = vec4(mix(col, vec3(1.0), smoothstep(-0.35, -0.75, d)) * k, k);
        return;
    }
    if (kind == 4) {
        vec2 h = vec2(q.x, q.y / 0.5);
        float d = abs(length(h) - 0.86) - 0.09;
        float al = clamp(0.5 - d / (e * 1.6), 0.0, 1.0) * A * 0.9;
        fragColor = vec4(col * al, al);
        return;
    }
    if (kind == 5) {
        float d = min(length(g - vec2(0.25, 0.1)) / 0.72,
                      min(length(g + vec2(0.32, -0.08)) / 0.62, length(g + vec2(0.0, 0.28)) / 0.66));
        float al = smoothstep(1.0, 0.55, d) * A;
        fragColor = vec4(col * al, al);
        return;
    }
    float d = max(max(abs(g.x), abs(g.y)), (abs(g.x) + abs(g.y)) * 0.72) - 0.8;
    float inn = clamp(0.5 - (d + 0.16) / e, 0.0, 1.0);
    float all = clamp(0.5 - d / e, 0.0, 1.0) * A;
    fragColor = vec4(mix(vec3(0.98, 0.97, 0.95), col * (q.y > 0.0 ? 1.12 : 0.85), inn) * all, all);
}
)GLSL";

static const char* BLIT_VS = R"GLSL(
uniform vec4 u_rect; // x, y, w, h in NDC [0..1]
out vec2 v_uv;
void main() {
    vec2 c = vec2(float(gl_VertexID & 1), float((gl_VertexID >> 1) & 1));
    v_uv = vec2(c.x, 1.0 - c.y); // QImage is top-down
    vec2 pos = u_rect.xy + c * u_rect.zw;
    gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

static const char* BLIT_FS = R"GLSL(
uniform sampler2D u_tex;
uniform float u_alpha;
in vec2 v_uv;
out vec4 fragColor;
void main() {
    fragColor = texture(u_tex, v_uv) * u_alpha;
}
)GLSL";

GLRenderer::~GLRenderer() { destroy(); }

bool GLRenderer::init(QOpenGLContext* ctx) {
    if (!ctx) return false;
    auto* f = ctx->extraFunctions();
    if (!f) return false;
    isES = ctx->isOpenGLES();
    QString hdr = glslHeader(isES);

    auto compile = [&](const char* vs, const char* fs, const char* name) -> std::unique_ptr<QOpenGLShaderProgram> {
        auto p = std::make_unique<QOpenGLShaderProgram>();
        if (!p->addShaderFromSourceCode(QOpenGLShader::Vertex, hdr + vs)) {
            qWarning() << name << "VS error:" << p->log();
            return nullptr;
        }
        if (!p->addShaderFromSourceCode(QOpenGLShader::Fragment, hdr + fs)) {
            qWarning() << name << "FS error:" << p->log();
            return nullptr;
        }
        if (!p->link()) {
            qWarning() << name << "link error:" << p->log();
            return nullptr;
        }
        return p;
    };

    catProg = compile(CAT_VS, CAT_FS, "cat");
    sparkProg = compile(SPARK_VS, SPARK_FS, "spark");
    blitProg = compile(BLIT_VS, BLIT_FS, "blit");
    if (!catProg || !sparkProg || !blitProg) return false;

    GLuint uIdx = f->glGetUniformBlockIndex(catProg->programId(), "CatUniforms");
    GLuint pIdx = f->glGetUniformBlockIndex(catProg->programId(), "CatPrims");
    if (uIdx != GL_INVALID_INDEX) f->glUniformBlockBinding(catProg->programId(), uIdx, 0);
    if (pIdx != GL_INVALID_INDEX) f->glUniformBlockBinding(catProg->programId(), pIdx, 1);

    f->glGenVertexArrays(1, &dummyVao);
    f->glGenVertexArrays(1, &sparkVao);
    f->glGenBuffers(1, &sparkVbo);
    f->glGenBuffers(1, &uboUniforms);
    f->glGenBuffers(1, &uboPrims);
    f->glGenTextures(1, &blitTex);

    f->glBindBuffer(GL_UNIFORM_BUFFER, uboUniforms);
    f->glBufferData(GL_UNIFORM_BUFFER, sizeof(Uniforms), nullptr, GL_DYNAMIC_DRAW);
    f->glBindBuffer(GL_UNIFORM_BUFFER, uboPrims);
    f->glBufferData(GL_UNIFORM_BUFFER, sizeof(Prim) * MAX_PRIMS, nullptr, GL_DYNAMIC_DRAW);
    f->glBindBuffer(GL_UNIFORM_BUFFER, 0);

    f->glBindVertexArray(sparkVao);
    f->glBindBuffer(GL_ARRAY_BUFFER, sparkVbo);
    f->glEnableVertexAttribArray(0);
    f->glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Spark), reinterpret_cast<void*>(offsetof(Spark, ab)));
    f->glVertexAttribDivisor(0, 1);
    f->glEnableVertexAttribArray(1);
    f->glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Spark), reinterpret_cast<void*>(offsetof(Spark, color)));
    f->glVertexAttribDivisor(1, 1);
    f->glEnableVertexAttribArray(2);
    f->glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Spark), reinterpret_cast<void*>(offsetof(Spark, shape)));
    f->glVertexAttribDivisor(2, 1);
    f->glBindVertexArray(0);
    f->glBindBuffer(GL_ARRAY_BUFFER, 0);

    f->glBindTexture(GL_TEXTURE_2D, blitTex);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    f->glBindTexture(GL_TEXTURE_2D, 0);

    ready = true;
    return true;
}

void GLRenderer::destroy() {
    if (!ready) return;
    if (QCoreApplication::instance()) {
        if (auto* ctx = QOpenGLContext::currentContext()) {
            auto* f = ctx->extraFunctions();
            if (dummyVao) f->glDeleteVertexArrays(1, &dummyVao);
            if (sparkVao) f->glDeleteVertexArrays(1, &sparkVao);
            if (sparkVbo) f->glDeleteBuffers(1, &sparkVbo);
            if (uboUniforms) f->glDeleteBuffers(1, &uboUniforms);
            if (uboPrims) f->glDeleteBuffers(1, &uboPrims);
            if (blitTex) f->glDeleteTextures(1, &blitTex);
        }
    }
    dummyVao = sparkVao = sparkVbo = uboUniforms = uboPrims = blitTex = 0;
    catProg.reset();
    sparkProg.reset();
    blitProg.reset();
    ready = false;
}

void GLRenderer::drawCat(const RigFrame& frame, int vpX, int vpY, int vpW, int vpH,
                         float scalePxPerUnit, V2 unitOffset, float alpha) {
    if (!ready || vpW <= 0 || vpH <= 0 || frame.prims.isEmpty()) return;
    auto* f = QOpenGLContext::currentContext()->extraFunctions();

    Uniforms u = frame.u;
    QVector<Prim> prims = frame.prims;
    u.view.x = scalePxPerUnit;
    u.view.y = float(vpH);
    if (unitOffset != V2{0.f, 0.f}) {
        for (auto& p : prims) {
            p.a.x -= unitOffset.x; p.a.y -= unitOffset.y;
            p.b.x -= unitOffset.x; p.b.y -= unitOffset.y;
            p.sh -= V4(unitOffset.x, unitOffset.y, unitOffset.x, unitOffset.y);
        }
        u.headC.x -= unitOffset.x;
        u.headC.y -= unitOffset.y;
    }
    int count = std::min<int>(prims.size(), MAX_PRIMS);
    u.view.z = float(count);

    f->glBindBuffer(GL_UNIFORM_BUFFER, uboUniforms);
    f->glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(Uniforms), &u);
    f->glBindBuffer(GL_UNIFORM_BUFFER, uboPrims);
    f->glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(Prim) * count, prims.constData());
    f->glBindBuffer(GL_UNIFORM_BUFFER, 0);

    f->glBindBufferBase(GL_UNIFORM_BUFFER, 0, uboUniforms);
    f->glBindBufferBase(GL_UNIFORM_BUFFER, 1, uboPrims);

    f->glViewport(vpX, vpY, vpW, vpH);
    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    catProg->bind();
    catProg->setUniformValue("u_vpOrigin", QVector2D(float(vpX), float(vpY)));
    catProg->setUniformValue("u_alpha", alpha);
    f->glBindVertexArray(dummyVao);
    f->glDrawArrays(GL_TRIANGLES, 0, 3);
    f->glBindVertexArray(0);
    catProg->release();
}

void GLRenderer::drawSparks(const QVector<Spark>& sparks, const QRectF& worldView,
                            int fbW, int fbH, float alpha) {
    if (!ready || sparks.isEmpty() || fbW <= 0 || fbH <= 0) return;
    auto* f = QOpenGLContext::currentContext()->extraFunctions();

    f->glViewport(0, 0, fbW, fbH);
    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    f->glBindBuffer(GL_ARRAY_BUFFER, sparkVbo);
    f->glBufferData(GL_ARRAY_BUFFER, sizeof(Spark) * sparks.size(), sparks.constData(), GL_STREAM_DRAW);
    f->glBindBuffer(GL_ARRAY_BUFFER, 0);

    sparkProg->bind();
    sparkProg->setUniformValue("u_view", QVector4D(float(worldView.x()), float(worldView.y()),
                                                   float(worldView.width()), float(worldView.height())));
    sparkProg->setUniformValue("u_alpha", alpha);
    f->glBindVertexArray(sparkVao);
    f->glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, sparks.size());
    f->glBindVertexArray(0);
    sparkProg->release();
}

void GLRenderer::drawImage(const QImage& srcImg, float x, float y, float w, float h,
                           int fbW, int fbH, float alpha) {
    if (!ready || srcImg.isNull() || fbW <= 0 || fbH <= 0 || w <= 0 || h <= 0) return;
    auto* f = QOpenGLContext::currentContext()->extraFunctions();
    QImage img = (srcImg.format() == QImage::Format_RGBA8888_Premultiplied)
                     ? srcImg
                     : srcImg.convertToFormat(QImage::Format_RGBA8888_Premultiplied);

    f->glActiveTexture(GL_TEXTURE0);
    f->glBindTexture(GL_TEXTURE_2D, blitTex);
    f->glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (img.width() != blitTexW || img.height() != blitTexH) {
        f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0,
                        GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
        blitTexW = img.width();
        blitTexH = img.height();
    } else {
        f->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, img.width(), img.height(),
                           GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
    }

    f->glViewport(0, 0, fbW, fbH);
    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    blitProg->bind();
    blitProg->setUniformValue("u_rect", QVector4D(x / float(fbW), y / float(fbH),
                                                  w / float(fbW), h / float(fbH)));
    blitProg->setUniformValue("u_tex", 0);
    blitProg->setUniformValue("u_alpha", alpha);
    f->glBindVertexArray(dummyVao);
    f->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    f->glBindVertexArray(0);
    blitProg->release();
    f->glBindTexture(GL_TEXTURE_2D, 0);
}

OffscreenRenderer& OffscreenRenderer::instance() {
    static OffscreenRenderer inst;
    return inst;
}

OffscreenRenderer::~OffscreenRenderer() {
    shutdown();
}

void OffscreenRenderer::shutdown() {
    if (!QCoreApplication::instance()) {
        ctx.release();
        surface.release();
        return;
    }
    if (ctx && surface && ctx->makeCurrent(surface.get())) {
        renderer.destroy();
        auto* f = ctx->extraFunctions();
        if (fbo) f->glDeleteFramebuffers(1, &fbo);
        if (colorTex) f->glDeleteTextures(1, &colorTex);
        ctx->doneCurrent();
    }
    fbo = colorTex = 0;
    fboW = fboH = 0;
    ctx.reset();
    surface.reset();
    tried = false;
    ok = false;
}

bool OffscreenRenderer::ensureInit() {
    if (tried) return ok;
    tried = true;

    auto tryFormat = [&](QSurfaceFormat::RenderableType type, int maj, int min, QSurfaceFormat::OpenGLContextProfile prof) -> bool {
        QSurfaceFormat fmt;
        fmt.setRenderableType(type);
        fmt.setVersion(maj, min);
        if (prof != QSurfaceFormat::NoProfile) fmt.setProfile(prof);
        fmt.setAlphaBufferSize(8);

        auto c = std::make_unique<QOpenGLContext>();
        c->setFormat(fmt);
        if (!c->create()) return false;

        auto s = std::make_unique<QOffscreenSurface>();
        s->setFormat(c->format());
        s->create();
        if (!s->isValid() || !c->makeCurrent(s.get())) return false;

        if (!renderer.init(c.get())) {
            c->doneCurrent();
            return false;
        }
        auto* f = c->extraFunctions();
        f->glGenFramebuffers(1, &fbo);
        f->glGenTextures(1, &colorTex);
        c->doneCurrent();

        ctx = std::move(c);
        surface = std::move(s);
        return true;
    };

    ok = tryFormat(QSurfaceFormat::OpenGL, 3, 3, QSurfaceFormat::CoreProfile) ||
         tryFormat(QSurfaceFormat::OpenGLES, 3, 0, QSurfaceFormat::NoProfile);
    if (!ok) qWarning() << "CatCursor: failed to initialize offscreen OpenGL context";
    return ok;
}

static QImage readFboImage(QOpenGLExtraFunctions* f, int w, int h) {
    QImage img(w, h, QImage::Format_RGBA8888_Premultiplied);
    f->glPixelStorei(GL_PACK_ALIGNMENT, 1);
    f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, img.bits());
    // Flip vertically from OpenGL bottom-up to QImage top-down
    QImage flipped(w, h, QImage::Format_RGBA8888_Premultiplied);
    int stride = w * 4;
    for (int y = 0; y < h; ++y) {
        std::memcpy(flipped.scanLine(y), img.constScanLine(h - 1 - y), stride);
    }
    return flipped;
}

QImage OffscreenRenderer::renderCat(const RigFrame& frame, const QRectF& crop, double scale) {
    if (!ensureInit()) return {};
    int w = std::max(1, int(std::lround(crop.width() * scale)));
    int h = std::max(1, int(std::lround(crop.height() * scale)));
    if (!ctx->makeCurrent(surface.get())) return {};
    auto* f = ctx->extraFunctions();

    f->glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    if (w != fboW || h != fboH) {
        f->glBindTexture(GL_TEXTURE_2D, colorTex);
        f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        f->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);
        fboW = w; fboH = h;
    }

    f->glViewport(0, 0, w, h);
    f->glClearColor(0.f, 0.f, 0.f, 0.f);
    f->glClear(GL_COLOR_BUFFER_BIT);
    renderer.drawCat(frame, 0, 0, w, h, float(scale), {float(crop.x()), float(crop.y())}, 1.f);
    QImage out = readFboImage(f, w, h);

    f->glBindFramebuffer(GL_FRAMEBUFFER, 0);
    ctx->doneCurrent();
    return out;
}

QImage OffscreenRenderer::renderSparks(const QVector<Spark>& sparks, const QRectF& view, double scale) {
    if (!ensureInit()) return {};
    int w = std::max(1, int(std::lround(view.width() * scale)));
    int h = std::max(1, int(std::lround(view.height() * scale)));
    if (!ctx->makeCurrent(surface.get())) return {};
    auto* f = ctx->extraFunctions();

    f->glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    if (w != fboW || h != fboH) {
        f->glBindTexture(GL_TEXTURE_2D, colorTex);
        f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        f->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);
        fboW = w; fboH = h;
    }

    f->glViewport(0, 0, w, h);
    f->glClearColor(0.f, 0.f, 0.f, 0.f);
    f->glClear(GL_COLOR_BUFFER_BIT);
    renderer.drawSparks(sparks, view, w, h, 1.f);
    QImage out = readFboImage(f, w, h);

    f->glBindFramebuffer(GL_FRAMEBUFFER, 0);
    ctx->doneCurrent();
    return out;
}

} // namespace cat
