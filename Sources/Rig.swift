import Foundation
import simd

/// Canvas: 240 x 220 units, ground point of the cat at (120, 58), y up.
let canvasW: Float = 240, canvasH: Float = 220
let originU = V2(120, 58)
private let camS: Float = 0.42, camC: Float = 0.9075     // camera looks down about 25 degrees

struct Prim {               // one rounded bone, already projected to the screen
    var a: SIMD4<Float>     // x, y, depth, radius
    var b: SIMD4<Float>
    var sh: SIMD4<Float>    // shadow end points on the ground
    var up: SIMD4<Float>    // "back of the cat" direction in view space, w = blend softness
    var info: SIMD4<Float>  // part, t0, t1, which ear (1 or -1)
}
struct Uniforms {
    var view = SIMD4<Float>()       // px per unit, height px, prim count, time
    var headC = SIMD4<Float>(), headF = SIMD4<Float>(), headL = SIMD4<Float>(), headU = SIMD4<Float>()
    var fur = SIMD4<Float>(), fur2 = SIMD4<Float>(), eye = SIMD4<Float>(), pupil = SIMD4<Float>(), outline = SIMD4<Float>()
    var line = SIMD4<Float>(), inner = SIMD4<Float>(), acc = SIMD4<Float>()
    var p1 = SIMD4<Float>()         // pattern, outline width, eye mode, eye open
    var p2 = SIMD4<Float>()         // mouth, spinner (-1 = none), nose, eye size
    var p3 = SIMD4<Float>()         // shadow alpha, pupil size, animal, unused
}
enum Part: Float { case body = 0, neck, head, foreleg, forelow, hindleg, hindlow, paw, ear, tail, acc, white, muzzle }

struct RigFrame {
    var prims: [Prim] = []
    var u = Uniforms()
    var head = V2(), earTop = V2(), paw = V2()
    var bones: [[V2]] = []
}

func projectGround(_ x: Float, _ y: Float) -> V2 { V2(x, y * camS) }

func buildRig(_ pose: Pose, style s: Style, heading: Float, eyes: EyeMode, spinner: Float, time: Float, shadow: Float = 1, wind: Float = 0) -> RigFrame {
    var out = RigFrame()
    let ch = cos(heading), sh = sin(heading)
    let cx = cos(pose.rollX), sx = sin(pose.rollX), cy = cos(pose.rollY), sy = sin(pose.rollY)
    let pivot: Float = 23
    let rolling = abs(pose.rollX) > 0.01 || abs(pose.rollY) > 0.01

    func rot(_ v: V3) -> V3 {
        guard rolling else { return v }
        let a = V3(v.x * cy + v.z * sy, v.y, -v.x * sy + v.z * cy)
        return V3(a.x, a.y * cx - a.z * sx, a.y * sx + a.z * cx)
    }
    func world(_ p: V3) -> V3 {
        var q = p; q.z -= pivot; q = rot(q); q.z += pivot
        q.x *= 1 - pose.squash * 0.5; q.y *= 1 - pose.squash * 0.5; q.z = q.z * (1 + pose.squash) + pose.lift
        return V3(q.x * ch - q.y * sh, q.x * sh + q.y * ch, q.z)
    }
    func viewDir(_ d: V3) -> V3 {
        let q = rot(d), w = V3(q.x * ch - q.y * sh, q.x * sh + q.y * ch, q.z)
        return V3(w.x, w.y * camS + w.z * camC, -w.y * camC + w.z * camS)
    }
    func proj(_ w: V3) -> V3 { V3(w.x + originU.x, w.y * camS + w.z * camC + originU.y, -w.y * camC + w.z * camS) }
    func ground(_ w: V3) -> V2 { V2(w.x + w.z * 0.24 + originU.x, (w.y - w.z * 0.02) * camS + originU.y - 1) }
    func flat(_ p: V3) -> V2 { let q = proj(world(p)); return V2(q.x, q.y) }

    func add(_ a: V3, _ ra: Float, _ b: V3, _ rb: Float, _ part: Part, k: Float, up: V3 = V3(0, 0, 1), t0: Float = 0, t1: Float = 1, side: Float = 0) {
        let wa = world(a), wb = world(b), pa = proj(wa), pb = proj(wb), ga = ground(wa), gb = ground(wb), u = viewDir(up)
        out.prims.append(Prim(a: SIMD4(pa, ra), b: SIMD4(pb, rb), sh: SIMD4(ga.x, ga.y, gb.x, gb.y), up: SIMD4(u, k), info: SIMD4(part.rawValue, t0, t1, side)))
    }

    // Bipedal chibi mascot rig for Sprout (analytic 4-leaf clover head, organic white face, shield+padlock chest, 4-leaf clover tail)
    if s.animal == .sprout {
        let sitAmt = clamp01((30 - pose.hip.z) / 14)
        let sleepAmt = clamp01((24 - pose.chest.z) / 10)
        let bowAmt = clamp01((30 - pose.chest.z) / 12) * (1 - sleepAmt) * (1 - pose.tuck)
        let stand = (1 - sleepAmt) * (1 - pose.tuck)

        let hipS = V3(-0.5, pose.hip.y * 0.40, mix(22.5, 16.0, sitAmt) + (pose.hip.z - 33) * 0.24 * (1 - sitAmt))
        let chestS = V3(0.2 + bowAmt * 4.5 + (pose.chest.x - 11) * 0.24, pose.chest.y * 0.40,
                        mix(34.5, 26.5, sitAmt) - bowAmt * 2.5 + (pose.chest.z - 34) * 0.24 * (1 - sitAmt))
        let headS = V3(1.2 + bowAmt * 5.5 + (pose.head.x - 23) * 0.22, pose.head.y * 0.46,
                       mix(77.0, 67.0, sitAmt) - bowAmt * 4.5 + (pose.head.z - 58) * 0.24 * (1 - sitAmt))

        let hipP = simd_mix(simd_mix(hipS, V3(-8, 0, 13), V3(repeating: sleepAmt)), V3(-4, 0, 20), V3(repeating: pose.tuck))
        let chestP = simd_mix(simd_mix(chestS, V3(4, 0, 16), V3(repeating: sleepAmt)), V3(4, 0, 25), V3(repeating: pose.tuck))
        let headP = simd_mix(simd_mix(headS, V3(12, 2, 39), V3(repeating: sleepAmt)), V3(5, 0, 40), V3(repeating: pose.tuck))

        let tw = 7.4 * s.chub, tr = 9.2 * s.chub
        let tAxis = simd_normalize(chestP - hipP + V3(0, 0, 0.001))
        let dorsal = simd_normalize(V3(-tAxis.z, 0, tAxis.x) + V3(0.001, 0, 0.001))
        add(hipP + V3(0, -tw, 0), tr, hipP + V3(0, tw, 0), tr, .body, k: 0, up: dorsal, t0: 0, t1: 0.5)
        add(chestP + V3(0, -tw, 0), tr, chestP + V3(0, tw, 0), tr, .body, k: 0, up: dorsal, t0: 0.5, t1: 1)
        add(hipP + V3(0, -tw, 0), tr, chestP + V3(0, -tw, 0), tr, .body, k: 0, up: dorsal)
        add(hipP + V3(0, tw, 0), tr, chestP + V3(0, tw, 0), tr, .body, k: 0, up: dorsal)

        let cyaw = cos(pose.headYaw), syaw = sin(pose.headYaw), cp = cos(pose.headPitch * 0.55), sp = sin(pose.headPitch * 0.55), cr2 = cos(pose.headRoll), sr = sin(pose.headRoll)
        let F = V3(cyaw * cp, syaw * cp, sp), L0 = V3(-syaw, cyaw, 0), U0 = simd_cross(F, L0)
        let L = L0 * cr2 + U0 * sr, U = U0 * cr2 - L0 * sr
        let hs = s.head
        let maneS = 0.78 + 0.22 * s.ears * (1 - pose.tuck * 0.18)
        func H(_ f: Float, _ l: Float, _ u: Float) -> V3 { headP + (F * f + L * l + U * u) * hs }

        // Single clean analytic 4-leaf clover head anchor (shader draws C-infinity clover mane + organic white face)
        add(H(2.0, 0, 0), 32.0 * hs * maneS, H(2.0, 0, 0.1), 32.0 * hs * maneS, .head, k: 0, up: U, t0: maneS, t1: hs)

        func bLeg(_ origFoot: V3, side: Float) {
            let d = origFoot - V3(-20, side * 7.5, 5)
            let legR = 6.5 * (0.85 + 0.15 * s.chub)
            let legY = side * (tw + tr - legR)
            let standFoot = V3(d.x * 0.45, legY, legR + max(0, d.z) * 0.95)
            let foot = simd_mix(simd_mix(simd_mix(standFoot, V3(9.5, legY, legR + 0.5), V3(repeating: sitAmt)), V3(-6, side * 9.5, legR), V3(repeating: sleepAmt)), V3(2, side * 7, 9), V3(repeating: pose.tuck))
            let root = hipP + V3(0, legY, -0.5)
            let knee = simd_mix(root, foot, V3(repeating: 0.36)) + V3(0.20 * (1 - sleepAmt), 0, 0)
            let toe = foot + V3(0.10, 0, 0)
            add(root, legR, knee, legR, .hindleg, k: 0, t1: 0.5)
            add(knee, legR, foot, legR, .hindlow, k: 0, t0: 0.5)
            add(foot, legR, toe, legR * 0.98, .paw, k: 0)
            out.bones.append([flat(root), flat(knee), flat(foot), flat(toe)])
        }
        bLeg(pose.hl, side: 1); bLeg(pose.hr, side: -1)

        func bArm(_ origPaw: V3, side: Float) {
            let d = origPaw - V3(13, side * 7, 5)
            let reach = clamp01((d.x - 6) / 14)
            let shY = side * (tw + tr - 0.5)
            let standHand = V3(0.8 + d.x * 0.85, side * (tw + tr + 2.8 - reach * 8.5) + d.y * 0.25, 21.8 + d.z * 0.85 + max(0, d.x) * 0.28)
            let hand = simd_mix(simd_mix(simd_mix(standHand, V3(8.5, side * (tw + tr + 2.2), 19.0), V3(repeating: sitAmt * (1 - reach))), V3(11, side * 8, 7), V3(repeating: sleepAmt)), V3(9, side * 6, 14), V3(repeating: pose.tuck))
            let shoulder = chestP + V3(0.4, shY, 0.8)
            let elbow = simd_mix(shoulder, hand, V3(repeating: 0.50)) + V3(-0.1, side * 0.35, 0.3)
            let tip = hand + simd_normalize(hand - elbow + V3(0, 0, -0.001)) * 0.4
            add(shoulder, 5.0, elbow, 4.8, .foreleg, k: 1.4, t1: 0.5, side: side)
            add(elbow, 4.8, hand, 4.6, .forelow, k: 0, t0: 0.5, side: side)
            add(hand, 4.6, tip, 4.5, .paw, k: 0, side: side)
            out.bones.append([flat(shoulder), flat(elbow), flat(hand), flat(tip)])
        }
        bArm(pose.fl, side: 1); bArm(pose.fr, side: -1)

        var tp = hipP + V3(-4.2, (tw + tr - 1.5) * stand, -9.8 * stand)
        var el = mix(-0.14, pose.tailUp * 0.20, 0.20), sd = 1.55 * stand + pose.tailSide * 0.35
        var tailBones = [flat(hipP), flat(tp)]
        let tn = 12, tSeg = 17.5 * s.tail * (1 - pose.tuck * 0.5) / Float(tn)
        for i in 0..<tn {
            let dir = V3(-cos(el) * cos(sd), cos(el) * sin(sd), sin(el))
            var q = tp + dir * tSeg
            if !rolling { q.z = max(q.z, 5.5) }
            let t0 = Float(i) / Float(tn), t1 = Float(i + 1) / Float(tn)
            add(tp, mix(2.75, 2.50, t0), q, mix(2.75, 2.50, t1), .tail, k: 0, up: V3(-1, 0, 0), t0: t0, t1: t1)
            tp = q; tailBones.append(flat(q))
            let u = Float(i) / Float(tn - 1)
            el += (0.105 + pose.tailCurl * 0.14) * (0.45 + 1.05 * u)
            sd += (-0.015 * stand + pose.tailSideCurl * 0.14 + pose.tailWave * sin(time * 3.2 - u * 3.0)) * 0.18
        }
        let tuftS = 0.86 + 0.14 * s.fluff
        let tuftC = tp + V3(0.8, 3.8 * stand, 2.5)
        add(tuftC, 8.4 * tuftS, tuftC + V3(0.2, 0, 0.1), 8.4 * tuftS, .tail, k: 0, up: V3(-1, 0, 0), t0: 0.9, t1: 1, side: 2)

        switch s.accessory {
        case .none: break
        case .collar, .bow:
            let n = chestP + V3(2, 0, 4.5), r = 11.5 * max(s.chub, hs)
            var prev = n + V3(r * 0.72, 0, 0)
            for i in 1...10 { let a = Float(i) / 10 * 2 * .pi, q = n + V3(cos(a) * r * 0.72, sin(a) * r, 0); add(prev, 2.2, q, 2.2, .acc, k: 0); prev = q }
            let c = n + V3(r * 0.85, 0, -0.5)
            if s.accessory == .collar { add(c, 3.6, c + V3(0.5, 0, -0.5), 3.6, .white, k: 0) }
            else {
                for y in [Float(1), -1] { add(c + V3(0, y, 0), 1.5, c + V3(0.5, y * 7.5, 0), 4.4, .acc, k: 0) }
                add(c + V3(1.5, 0, 0), 2.2, c + V3(1.5, 0, 0.1), 2.2, .white, k: 0)
            }
        case .cape:
            for y in [Float(0), -1, 1] {
                let flap = sin(time * (4 + 13 * wind) + y * 1.3) * (0.6 + 4.4 * wind)
                let a = chestP + V3(-7, y * 8, 3), b = simd_mix(chestP, hipP, V3(repeating: 0.55)) + V3(-13 - 5 * wind, y * 11, flap * 0.4)
                var c = hipP + V3(-16 - 14 * wind, y * 14, -2 + flap), d = c + simd_mix(V3(-4, y * 2, -9), V3(-15, y * 3, 2 - flap * 1.5), V3(repeating: wind))
                if !rolling { c.z = max(c.z, 7); d.z = max(d.z, 5) }
                add(a, 4.8, b, 5.2, .acc, k: 3); add(b, 5.2, c, 5.6, .acc, k: 3); add(c, 5.6, d, 4.8, .acc, k: 3)
            }
        case .santa:
            let tilt = sin(time * 2) * 2
            var prev = H(2, 14, 40)
            for i in 1...10 { let a = Float(i) / 10 * 2 * .pi, q = H(2 + 10 * -sin(a), 14 * cos(a), 40); add(prev, 3.8, q, 3.8, .white, k: 0); prev = q }
            add(H(2, 0, 42), 11.5, H(-3, 4, 57), 5.5, .acc, k: 0)
            add(H(-3, 4, 57), 5.5, H(-10, 14 + tilt, 58), 2.6, .acc, k: 1)
            add(H(-11, 18 + tilt, 54), 4.8, H(-11, 18 + tilt, 54.1), 4.8, .white, k: 0)
        }

        let hc = proj(world(H(2.0, 0, 0)))
        out.u.headC = SIMD4(hc, 22.0 * hs)
        out.u.headF = SIMD4(viewDir(F), 0); out.u.headL = SIMD4(viewDir(L), 0); out.u.headU = SIMD4(viewDir(U), 0)
        out.u.fur = NSColorCache.rgba(s.fur); out.u.fur2 = NSColorCache.rgba(s.fur2); out.u.eye = NSColorCache.rgba(s.eye); out.u.pupil = NSColorCache.rgba(s.pupil)
        out.u.outline = NSColorCache.rgba(s.outline); out.u.inner = NSColorCache.rgba(s.inner); out.u.acc = NSColorCache.rgba(s.accessoryColor)
        out.u.line = NSColorCache.rgba(s.inner)
        out.u.p1 = SIMD4(Float(s.pattern.rawValue), 3.2 * s.outlineWidth, eyes.rawValue, pose.eyeOpen)
        out.u.p2 = SIMD4(pose.mouth, spinner, s.nose ? 1 : 0, s.eyeSize)
        out.u.p3 = SIMD4(0.17 * shadow, s.pupilSize, Float(Animal.allCases.firstIndex(of: s.animal)!), maneS)
        out.u.view.z = Float(out.prims.count); out.u.view.w = time
        out.head = V2(hc.x, hc.y)
        let e1 = flat(H(0, 14, 44)), e2 = flat(H(0, -14, 44))
        out.earTop = V2(hc.x, max(e1.y, e2.y))
        let lead = clamp01((pose.fr.x - pose.fl.x) / 12 + 0.5)
        out.paw = flat(simd_mix(V3(16, 14, 20), V3(16, -14, 20), V3(repeating: lead)) * stand + V3(12, 0, 8) * (1 - stand))
        out.bones.append(tailBones); out.bones.append([flat(hipP), flat(chestP), flat(headP)])
        return out
    }

    // Torso
    let axis = simd_normalize(pose.chest - pose.hip)
    let dorsal = simd_normalize(V3(-axis.z, 0, axis.x) + V3(0, 0, 0.001))
    let hr = pose.hipR * s.chub, cr = pose.chestR * s.chub
    add(pose.hip, hr, pose.chest, cr, .body, k: 0, up: dorsal)

    // Head frame
    let cyaw = cos(pose.headYaw), syaw = sin(pose.headYaw), cp = cos(pose.headPitch), sp = sin(pose.headPitch), cr2 = cos(pose.headRoll), sr = sin(pose.headRoll)
    let F = V3(cyaw * cp, syaw * cp, sp), L0 = V3(-syaw, cyaw, 0), U0 = simd_cross(F, L0)
    let L = L0 * cr2 + U0 * sr, U = U0 * cr2 - L0 * sr
    let hs = s.head * 1.1
    func H(_ f: Float, _ l: Float, _ u: Float) -> V3 { pose.head + (F * f + L * l + U * u) * hs }
    let neckEnd = simd_mix(pose.chest, pose.head, V3(repeating: 0.6))
    add(pose.chest, cr * 0.92, neckEnd, 13 * hs, .neck, k: 9, up: dorsal)
    let R = 19 * hs
    add(H(-1.5, 0, 2), 18 * hs, H(3, 0, -3), 16 * hs, .head, k: 8, up: U)
    if s.animal == .fox || s.animal == .dog { add(H(8, 0, -6), 10 * hs, H(s.animal == .fox ? 23 : 19, 0, -7), (s.animal == .fox ? 3.2 : 7) * hs, .muzzle, k: 5, up: U) }
    if s.animal == .bear { add(H(8, 0, -6), 9 * hs, H(15, 0, -6), 7 * hs, .muzzle, k: 3, up: U) }

    // Ears
    let e = s.ears, back = pose.earBack
    for side in [Float(1), -1] {
        switch s.animal {
        case .bunny:
            let flop = 0.12 + back * 0.7
            let mid = H(-3 - 18 * flop, side * 9, 12 + 22 * e), tip = H(-4 - 46 * flop, side * (11 + 6 * flop), 10 + 46 * e * (1 - flop * 0.5))
            add(H(-1, side * 7, 11), 6, mid, 7.2, .ear, k: 5, up: F, t0: 0, t1: 0.5, side: side)
            add(mid, 7.2, tip, 3.6, .ear, k: 3, up: F, t0: 0.5, t1: 1, side: side)
        case .bear:
            add(H(-2, side * 12, 12), 7 * e, H(-3 - 4 * back, side * 14, 17), 7 * e, .ear, k: 2, up: F, side: side)
        case .dog:
            add(H(-2, side * 13, 12), 6, H(-3 - 6 * back, side * 20, 6), 7.5 * e, .ear, k: 3, up: F, t1: 0.5, side: side)
            add(H(-3 - 6 * back, side * 20, 6), 7.5 * e, H(-2 - 12 * back, side * 21, 6 - 15 * e), 6 * e, .ear, k: 2, up: F, t0: 0.5, side: side)
        default:
            // Two bones, wide in the middle, for a leaf shape instead of a spike.
            let tall = (24 - 6 * back) * e * (1 - pose.tuck * 0.55)
            let mid = H(-2.5 - 4 * back, side * (11 + 2 * back), 9 + tall * 0.5), tip = H(-4 - 11 * back, side * (13 + 6 * back), 9 + tall)
            add(H(-2, side * 9, 7), 10.5, mid, 6.9, .ear, k: 6, up: F, t0: 0, t1: 0.5, side: side)
            add(mid, 6.9, tip, 1.5 + pose.tuck * 3, .ear, k: 5, up: F, t0: 0.5, t1: 1, side: side)
        }
    }

    // Legs: shoulder -> knee -> paw
    func leg(_ root: V3, _ paw: V3, front: Bool) {
        let bend: Float = front ? -2 : 4
        let knee = simd_mix(root, paw, V3(repeating: 0.52)) + V3(bend, 0, 0)
        let foot = paw + V3(3.2, 0, 0)
        add(root, front ? 8 : 9.4, knee, 6.7, front ? .foreleg : .hindleg, k: 6, t1: 0.5)
        add(knee, 6.7, paw, 6, front ? .forelow : .hindlow, k: 4, t0: 0.5)
        add(paw, 6.2, foot, 6, .paw, k: 2)
        out.bones.append([flat(root), flat(knee), flat(paw), flat(foot)])
    }
    leg(pose.chest + V3(0, 6, -3), pose.fl, front: true); leg(pose.chest + V3(0, -6, -3), pose.fr, front: true)
    leg(pose.hip + V3(-1, 7, -3), pose.hl, front: false); leg(pose.hip + V3(-1, -7, -3), pose.hr, front: false)

    // Tail
    var tp = pose.hip + pose.tailBase, el = pose.tailUp, sd = pose.tailSide
    var tailBones = [flat(pose.hip), flat(tp)]
    let short = s.animal == .bunny || s.animal == .bear
    if short {
        let n = pose.hip + V3(-hr * 0.95, 0, 4)
        add(n, 7 * s.tail, n + V3(-1, 0, 1), 7 * s.tail, s.animal == .bunny ? .white : .tail, k: 1)
    } else {
        let n = 18, seg = 60 * s.tail * (1 - pose.tuck * 0.55) / Float(n)
        for i in 0..<n {
            let dir = V3(-cos(el) * cos(sd), cos(el) * sin(sd), sin(el))
            var q = tp + dir * seg
            if !rolling { q.z = max(q.z, 4.5) }
            let t0 = Float(i) / Float(n), t1 = Float(i + 1) / Float(n)
            func rad(_ t: Float) -> Float {
                let thin = 5.2 - 2.2 * t
                return thin + (s.fluff - 1) * 4.2 * sin(.pi * min(1, 0.12 + t * 0.86)) + (t == 0 ? 0.8 : 0)
            }
            add(tp, rad(t0), q, rad(t1), .tail, k: i == 0 ? 7 : 1.5, up: V3(-1, 0, 0), t0: t0, t1: t1)
            tp = q; tailBones.append(flat(q))
            // Curls more towards the tip, with a slow wave running down it.
            let u = Float(i) / Float(n - 1), share = 7 / Float(n) * (0.55 + 0.9 * u)
            el += pose.tailCurl * 1.16 * share; sd += (pose.tailSideCurl + pose.tailWave * sin(time * 3.2 - u * 3.4)) * share
        }
    }

    // Accessories
    switch s.accessory {
    case .none: break
    case .collar, .bow:
        let n = simd_mix(pose.chest, pose.head, V3(repeating: 0.42)), f = simd_normalize(pose.head - pose.chest)
        let fw = simd_normalize(V3(f.z, 0, -f.x) + V3(0.001, 0, 0)), r = 12.6 * max(s.chub, hs)
        var prev = n + fw * r * 0.9
        for i in 1...10 {
            let a = Float(i) / 10 * 2 * .pi, q = n + (fw * cos(a) * 0.9 + V3(0, 1, 0) * sin(a)) * r
            add(prev, 2.6, q, 2.6, .acc, k: 0); prev = q
        }
        let c = n + fw * (r + 2.5) - f * 1
        if s.accessory == .collar { add(c - f * 2.5, 4, c - f * 3, 4, .white, k: 0) }
        else {
            for y in [Float(1), -1] { add(c + V3(0, y * 1, 0), 1.6, c + V3(0, y * 8.5, 0) + f * 0.5, 5, .acc, k: 0) }
            add(c + fw * 2, 2.6, c + fw * 2, 2.5, .white, k: 0)
        }
    case .cape:
        // Three soft strands from the shoulders, close enough to read as one cloth.
        let back = simd_normalize(pose.hip - pose.chest), n = simd_mix(pose.chest, pose.head, V3(repeating: 0.3))
        for y in [Float(0), -1, 1] {
            let flap = sin(time * (4 + 13 * wind) + y * 1.3) * (0.6 + 4.4 * wind)
            let a = n + V3(-3, y * 7, 3), b = simd_mix(pose.chest, pose.hip, V3(repeating: 0.55)) + dorsal * (hr + 1.5 + 5 * wind) + V3(0, y * 9, flap * 0.4)
            var c = pose.hip + dorsal * (hr + 0.5 + 9 * wind) + back * (6 + 10 * wind) + V3(0, y * 12, flap)
            var d = c + simd_mix(V3(-5, y * 2, -14), V3(-19, y * 3, 3) + V3(0, 0, -flap * 1.7), V3(repeating: wind))
            if !rolling { c.z = max(c.z, 7); d.z = max(d.z, 5) }
            add(a, 5, b, 5.5, .acc, k: 3); add(b, 5.5, c, 6, .acc, k: 3); add(c, 6, d, 5, .acc, k: 3)
        }
        let f = simd_normalize(pose.head - pose.chest), fw = simd_normalize(V3(f.z, 0, -f.x) + V3(0.001, 0, 0)), r = 12.4 * max(s.chub, hs), o = simd_mix(pose.chest, pose.head, V3(repeating: 0.4))
        var prev = o + fw * r * 0.9
        for i in 1...10 { let g = Float(i) / 10 * 2 * .pi, q = o + (fw * cos(g) * 0.9 + V3(0, 1, 0) * sin(g)) * r; add(prev, 2.8, q, 2.8, .acc, k: 0); prev = q }
    case .santa:
        let tilt = sin(time * 2) * 2
        var prev = H(1, 12.5, 14.5)
        for i in 1...10 { let a = Float(i) / 10 * 2 * .pi, q = H(1 + 10 * -sin(a), 12.5 * cos(a), 14.5); add(prev, 3.6, q, 3.6, .white, k: 0); prev = q }
        add(H(0, 0, 17), 11.5, H(-5, 4, 33), 5.5, .acc, k: 0)
        add(H(-5, 4, 33), 5.5, H(-12, 14 + tilt, 34), 2.6, .acc, k: 1)
        add(H(-13, 18 + tilt, 30), 4.8, H(-13, 18 + tilt, 30.1), 4.8, .white, k: 0)
    }

    // Face frame, colours and switches for the shader
    let hc = proj(world(H(1.2, 0, 0)))
    let furC = NSColorCache.rgba(s.fur), lum = simd_dot(V3(furC.x, furC.y, furC.z), V3(0.3, 0.59, 0.11))
    out.u.headC = SIMD4(hc, R)
    out.u.headF = SIMD4(viewDir(F), 0); out.u.headL = SIMD4(viewDir(L), 0); out.u.headU = SIMD4(viewDir(U), 0)
    out.u.fur = furC; out.u.fur2 = NSColorCache.rgba(s.fur2); out.u.eye = NSColorCache.rgba(s.eye); out.u.pupil = NSColorCache.rgba(s.pupil)
    out.u.outline = NSColorCache.rgba(s.outline); out.u.inner = NSColorCache.rgba(s.inner); out.u.acc = NSColorCache.rgba(s.accessoryColor)
    let l3 = V3(furC.x, furC.y, furC.z)
    out.u.line = SIMD4(lum < 0.25 ? l3 + (V3(repeating: 1) - l3) * 0.26 : l3 * 0.72, 1)
    out.u.p1 = SIMD4(Float(s.pattern.rawValue), 3.4 * s.outlineWidth, eyes.rawValue, pose.eyeOpen)
    out.u.p2 = SIMD4(pose.mouth, spinner, s.nose ? 1 : 0, s.eyeSize)
    out.u.p3 = SIMD4(0.17 * shadow, s.pupilSize, Float(Animal.allCases.firstIndex(of: s.animal)!), 0)
    out.u.view.z = Float(out.prims.count); out.u.view.w = time
    out.head = V2(hc.x, hc.y)
    let e1 = flat(H(-4, 13, 38)), e2 = flat(H(-4, -13, 38))
    out.earTop = V2(hc.x, max(e1.y, e2.y))
    let lead = clamp01((pose.fr.x - pose.fl.x) / 12 + 0.5)
    out.paw = flat(simd_mix(pose.fl, pose.fr, V3(repeating: lead)) + V3(5, 0, -4))
    out.bones.append(tailBones)
    out.bones.append([flat(pose.hip), flat(simd_mix(pose.hip, pose.chest, V3(repeating: 0.5))), flat(pose.chest), flat(neckEnd), flat(pose.head)])
    out.bones.append([flat(pose.head), flat(H(-2, 9, 14)), flat(H(-4, 13, 36))]); out.bones.append([flat(pose.head), flat(H(-2, -9, 14)), flat(H(-4, -13, 36))])
    return out
}

import AppKit
enum NSColorCache {
    private static var map: [String: SIMD4<Float>] = [:]
    static func rgba(_ h: String) -> SIMD4<Float> {
        if let c = map[h] { return c }
        if map.count > 400 { map.removeAll() }
        let c = NSColor(hex: h).rgba; map[h] = c; return c
    }
}
