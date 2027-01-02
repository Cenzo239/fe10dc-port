#!/usr/bin/env python3
r"""The coat in the special attacks of the battle models on the map (docs/port/BATTLE_MODELS.md, "Coats in the special
attacks"): the map motion knows nothing of the battle model's skirts and coat tails, they stayed stiff on the hips and
the legs went through. Here the strands hang: a small simulation with gravity, drag and the legs as round bars, the
strands of one coat hold on to each other, and each one wants to keep the shape it has on the standing body.

  clear(files, "zu/<model>", raw motion) -> motion          the coat, over the legs
  clear(files, "zu/<model>", raw motion, cape(r"Mant\d")) -> motion    a cape round the shoulders, over arms, chest and legs

Pure Python, no packages. Game data: never commit the output.
"""
import functools
import math
import re

import battle_retarget as br
import battle_stances as st
from battle_retarget import gmodel

STRAND = re.compile(r"(?!Belt|.*West|.*Armor|HipCover$)[A-Za-z_]*([Ss]kirt|Skiet|[Cc]loth|[Cc]over|Cape|Kimono|Coat)_?\d")
STEPS, FALL, DRAG = 4, 0.035, 0.50   # steps per frame, fall per frame^2, speed kept per frame
SHAPE = 0.10                         # pull per frame to the shape of the standing body
WIDE = math.cos(math.radians(65))    # a piece turns no further than this from that shape
# what hangs: (joint it hangs on, names of its joints, limbs under it as (from, to, more joints with their points), how
# much a push out of a limb goes up, how far it stays off the limbs)
LEGS = [(s + a, s + b, tuple(s + x for x in m)) for s in ("Left", "Right") for a, b, m in
        (("UpLeg", "Leg", ("UpLeg", "UpLegRoll")), ("Leg", "Foot", ("Leg", "LegRoll")), ("Foot", "ToeBase", ("Foot", "ToeBase")))]
ARMS = [(s + a, s + b, tuple(s + x for x in m)) for s in ("Left", "Right") for a, b, m in
        (("Arm", "ForeArm", ("Arm", "ArmRoll")), ("ForeArm", "Hand", ("ForeArm", "ForeArmRoll")))]
SKIN = 0.10                          # cloth stays this far off the leg (battle units)
COAT = ("Hips", STRAND, tuple(LEGS), 0.35, SKIN)
BODY = tuple([("Hips", "Spine2", ("Hips", "Spine", "Spaine", "Spine1"))] + LEGS[:2] + LEGS[3:5])


def cape(pat, arms=True, room=SKIN, robe=()):
    """the cape whose strands are named pat; arms: it lies round the shoulders over the arms, not behind them; room: how far it stays off
    the limbs, more where a wide robe is under it; robe: [joint, ..] of each strand of that robe"""
    return ("Spine2", re.compile(pat), (tuple(ARMS) if arms else ()) + BODY + ((LEGS[2], LEGS[5]) if robe else ()) + tuple((a, b, ()) for c in robe for a, b in zip(c, c[1:])), 1.5 if arms else 0.35, room)

add = lambda u, v, f=1.0: [u[0] + v[0] * f, u[1] + v[1] * f, u[2] + v[2] * f]  # noqa: E731
dot = lambda u, v: u[0] * v[0] + u[1] * v[1] + u[2] * v[2]  # noqa: E731


@functools.lru_cache(4)
def weighted(files, sub):
    """joint -> [(place in the joint's own space, weight)] of the skinned points"""
    mo, bs = st.body(files, sub), st.scene(files, sub)
    rest, out = bs.world_matrices(), {}
    inv = {}
    if not mo.envelope:
        return out
    mats = {i: gmodel.mat_mul(rest[i], bs.nodes[i].inv_bind) for i in mo.envelope.bone_nodes()}
    vs = mo.envelope.vertices
    for v in (vs.values() if isinstance(vs, dict) else vs):
        p = gmodel.mat_apply(mo.envelope.blend_matrix(v["influences"], mats), v["pos"])
        for b, w in v["influences"]:
            if w >= 0.3:
                if b not in inv:
                    inv[b] = (br.tr(br.rot(rest[b])), br.pos(rest[b]))
                r, o = inv[b]
                out.setdefault(b, []).append((br.mul_v(r, add(p, o, -1.0)), w))
    return out


@functools.lru_cache(4)
def strands(files, sub, kind=COAT):
    """[[joint, ..]] and the free end of each strand in its last joint's space; a strand that forks gives one per end"""
    bs = st.scene(files, sub)
    hip = next(x.index for x in bs.nodes if x.name == kind[0])
    kids = {}
    for x in bs.nodes:
        if x.parent >= 0:
            kids.setdefault(x.parent, []).append(x.index)
    out = []

    def go(c):
        k = [i for i in kids.get(c[-1], []) if kind[1].match(bs.nodes[i].name) or re.match(r"joint\d+$", bs.nodes[i].name)]
        for i in k:
            go(c + [i])
        if not k:
            out.append(c)
    for i in kids.get(hip, []):
        if kind[1].match(bs.nodes[i].name):
            go([i])
    pts, rest, tips = weighted(files, sub), bs.world_matrices(), []
    for c in out:
        o = br.pos(rest[c[-1]])
        d = br.norm(add(o, br.pos(rest[c[-2]]), -1.0)) if len(c) > 1 else [0.0, -1.0, 0.0]
        d = br.mul_v(br.tr(br.rot(rest[c[-1]])), d)
        far = max([dot(p, d) for p, _ in pts.get(c[-1], [])] or [0.0])
        tips.append([x * max(0.15, far) for x in d])
    return out, tips


def bars(files, sub, kind=COAT):
    """the limbs: (joint, next joint, thickness at both ends)"""
    bs, pts = st.scene(files, sub), weighted(files, sub)
    at = {x.name: x.index for x in bs.nodes}
    rest, out = bs.world_matrices(), []
    for a, b, more in kind[2]:
        if a not in at or b not in at:
            continue
        o, u = br.pos(rest[at[a]]), add(br.pos(rest[at[b]]), br.pos(rest[at[a]]), -1.0)
        got = ([], [])
        for k in (at[m] for m in more if m in at):
            for p, w in pts.get(k, []):
                q = add(add(br.mul_v(br.rot(rest[k]), p), br.pos(rest[k])), o, -1.0)
                t = dot(q, u) / dot(u, u)
                if w >= 0.6 and 0.1 < t < 0.95:
                    d = add(q, u, -t)
                    got[t > 0.5].append(math.sqrt(dot(d, d)))
        r = [min(sorted(g)[int(len(g) * 0.95)], 1.1) if g else 0.25 if more else 0.12 for g in got]
        out.append((at[a], at[b], r[0], r[1]))
    return out


def clear(files, sub, raw, kind=COAT):
    bs = st.scene(files, sub)
    cols, tips = strands(files, sub, kind)
    if not cols:
        return raw
    a = gmodel.GAnim(raw)
    s, e = a.start_frame, a.end_frame
    n = e - s + 1
    fl, ch = a.channels(s, e)
    rest = bs.world_matrices()
    hip = next(x.index for x in bs.nodes if x.name == kind[0])
    legs = bars(files, sub, kind)
    poses = [bs.world_matrices(a.sample(s + t)) for t in range(n)]
    idle = br.tr(br.rot(rest[hip]))
    # points: one per joint (strands that fork share the trunk) and one free end per strand
    index, parent, where = {}, [], []
    lines = []
    for c, tip in zip(cols, tips):
        line = []
        for k, i in enumerate(c + ["tip"]):
            key = tuple(c[:k + 1]) if i != "tip" else tuple(c) + ("tip",)
            if key not in index:
                index[key] = len(parent)
                parent.append(line[-1] if line else -1)
                where.append((i, None) if i != "tip" else (c[-1], tip))
            line.append(index[key])
        lines.append(line)
    count = len(parent)

    def stiff(w):
        """where the points are when the coat sits on the hips as in the motion"""
        return [br.pos(w[i]) if tip is None else add(br.pos(w[i]), br.mul_v(br.rot(w[i]), tip)) for i, tip in where]
    # neighbours round the hips, on the same height of the strand
    guard = gmodel.GAnim(next(c for c in (st.clip(files, sub.split("/")[1], w, "pois") for w in st.FIRST + ("no",)) if c))
    guard = bs.world_matrices(guard.sample(guard.start_frame))
    back = br.tr(br.yaw_m(br.mul(br.rot(guard[hip]), idle)))
    mid = br.pos(guard[hip])
    home = [br.mul_v(back, add(x, mid, -1.0)) for x in stiff(guard)]   # the standing body, seen from its hips, heading taken out
    mid = [0.0, 0.0, 0.0]
    side = [None] * count   # away from the body
    for line in lines:
        x = home[line[0]]
        for i in line:
            side[i] = br.norm([x[0], 0.0, x[2]])
    order = sorted(range(len(lines)), key=lambda c: math.atan2(home[lines[c][1]][0] - mid[0], home[lines[c][1]][2] - mid[2]))
    ties = set()
    for x, y in zip(order, order[1:] + order[:1]):
        for p in lines[x][1:]:
            q = min(lines[y][1:], key=lambda q: abs(home[p][1] - home[q][1]))
            d = math.dist(home[p], home[q])
            if p != q and abs(home[p][1] - home[q][1]) < 0.6 and d < 2.2:
                ties.add((min(p, q), max(p, q), d))
    ties = sorted(ties)
    poly = [stiff(w) for w in poses]
    size = [math.dist(poly[0][p], poly[0][parent[p]]) if parent[p] >= 0 else 0.0 for p in range(count)]
    heads = []   # the hips' heading without their tilt
    for w in poses:
        h = br.mul(br.rot(w[hip]), idle)
        heads.append(br.mul(br.align([h[0][1], h[1][1], h[2][1]], [0.0, 1.0, 0.0]), h))
    p = None
    out = []

    def push(q, bar, room, o):
        """q out of the legs, to the side o its strand hangs on (over the top of a leg that points that way)"""
        for (ax, bx, r0, r1) in bar:
            u = add(bx, ax, -1.0)
            m = dot(u, u) or 1.0
            d = add(q, ax, -1.0)
            f = min(1.0, max(0.0, dot(d, u) / m))
            d = add(d, u, -f)
            r = r0 + (r1 - r0) * f + room
            if f in (0.0, 1.0) and dot(d, d) > r * r:
                continue
            g = [o[0], kind[3], o[2]]
            g = br.norm(add(g, u, -dot(g, u) / m))
            x = dot(d, g)
            side2 = dot(d, d) - x * x
            if side2 < r * r:
                x = math.sqrt(r * r - side2) - x
                if 0 < x < 2.5:
                    q = add(q, g, x)
        return q
    for t in range(-40, n):
        w = poses[max(0, t)]
        was = poses[max(0, t - 1)]
        fix, fix0 = poly[max(0, t)], poly[max(0, t - 1)]
        o = br.pos(w[hip])
        goal = [add(o, br.mul_v(heads[max(0, t)], x)) for x in home]
        out_i = [br.mul_v(heads[max(0, t)], x) for x in side]
        if p is None:
            p, v = [list(x) for x in goal], [[0.0] * 3 for _ in goal]
        for k in range(1, STEPS + 1):
            f = k / float(STEPS)
            bar = [(add([x * (1 - f) for x in br.pos(was[i])], br.pos(w[i]), f), add([x * (1 - f) for x in br.pos(was[j])], br.pos(w[j]), f), r0, r1) for i, j, r0, r1 in legs]
            old = p
            p = []
            for i in range(count):
                if parent[i] < 0:
                    p.append(add([x * (1 - f) for x in fix0[i]], fix[i], f))
                    continue
                q = add(old[i], v[i], 1.0 / STEPS)
                q[1] -= FALL / STEPS * 0.5
                # the shape: where the strand would point from where its upper end is now
                u = parent[i]
                want = add(p[u], add(goal[i], goal[u], -1.0))
                p.append(add(q, add(want, q, -1.0), SHAPE / STEPS * 2))
            for turn in range(3):
                for x, y, d in ties:
                    g = add(p[y], p[x], -1.0)
                    m = math.sqrt(dot(g, g)) or 1.0
                    off = (m - d) / m * (0.25 if m > d else 0.10)
                    if parent[x] >= 0:
                        p[x] = add(p[x], g, off)
                    if parent[y] >= 0:
                        p[y] = add(p[y], g, -off)
                    h = [(i + j) / 2 for i, j in zip(p[x], p[y])]   # the cloth between them
                    z = push(h, bar, kind[4], br.norm(add(out_i[x], out_i[y])))
                    if z != h:
                        z = add(z, h, -1.0)
                        if parent[x] >= 0:
                            p[x] = add(p[x], z)
                        if parent[y] >= 0:
                            p[y] = add(p[y], z)
                for i in range(count):
                    u = parent[i]
                    if u < 0:
                        continue
                    h = [(x + y) / 2 for x, y in zip(p[i], p[u])]
                    z = push(h, bar, kind[4], out_i[i])
                    if z != h:
                        p[i] = add(p[i], add(z, h, -1.0), 1.5)
                    q = push(p[i], bar, kind[4], out_i[i])
                    q[1] = max(q[1], 0.08)
                    g = br.norm(add(q, p[u], -1.0))
                    d = br.norm(add(goal[i], goal[u], -1.0))
                    c = dot(g, d)
                    if c < WIDE:
                        z = br.norm(add(g, d, -c))
                        g = [x * WIDE + y * math.sqrt(1 - WIDE * WIDE) for x, y in zip(d, z)]
                    p[i] = add(p[u], g, size[i] / (math.sqrt(dot(g, g)) or 1.0))
            v = [[(x - y) * STEPS * DRAG ** (1.0 / STEPS) for x, y in zip(q, z)] for q, z in zip(p, old)]
            for q in v:
                q[1] -= FALL / STEPS
                m = math.sqrt(dot(q, q))
                if m > 1.2:
                    q[:] = [x * 1.2 / m for x in q]
        if t >= 0:
            out.append([list(x) for x in p])
    # a little calmer, then the joints: each one turns so that its piece points where the simulation has it
    soft = [[[sum(out[min(n - 1, max(0, t + d))][i][k] * f for d, f in ((-1, 0.25), (0, 0.5), (1, 0.25))) for k in range(3)] for i in range(count)] for t in range(n)]
    jobs, done = [], set()
    for c, line in zip(cols, lines):
        for k, i in enumerate(c):
            if i not in done:
                done.add(i)
                jobs.append((i, line[k], line[k + 1]))
    eu = {i: [] for i, _, _ in jobs}
    for t in range(n):
        w, new = poses[t], {}
        for i, lo, hi in jobs:   # (upper joints first)
            d0 = br.mul_v(heads[t], add(home[hi], home[lo], -1.0))
            d1 = add(soft[t][hi], soft[t][lo], -1.0)
            new[i] = br.mul(br.align(d0, d1), br.mul(heads[t], br.mul(back, br.rot(guard[i]))))
            up = bs.nodes[i].parent
            eu[i].append(br.track_euler(bs.nodes[i], br.mul(br.tr(new.get(up) or br.rot(w[up])), new[i])))
    for i, x in eu.items():
        fl[i] = fl.get(i, 0) | 0x10
        for k in range(3):
            ch.setdefault(i, {})[3 + k] = [q[k] for q in x]
    return br.sort_tracks(br.write_ga(a, [(i, fl[i], {k: (br.unwrap(x) if 3 <= k < 6 else x) for k, x in c.items()}) for i, c in sorted(ch.items())], s, e))
