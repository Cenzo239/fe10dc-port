#!/usr/bin/env python3
"""The special attacks (arc*_N.ga, Sol, Stun, Flare ..) and double strikes of the battle models on the map, after
battle_stances.py and battle_attacks.py (docs/port/BATTLE_MODELS.md, "The special attacks"):

  spin       the map motion turns the lance in the hand (its own joint under the hand marker); the battle model has one
             joint for the weapon, so that turn goes on it. Without it Fiona's lance pointed backwards in Sol.
  soft_ends  the map motion starts and ends in the map model's stance, the unit stands in the battle stance: the first
             and last frames go over into that one (a wyvern hovers 4 units lower there and dropped at once after Stun).
  glide      the wyverns' way home after Stun takes longer, so that they sink into the stance.
  follow     a weapon that strikes twice (Amiti, the brave weapons): the second strike (bat_att2) comes out of the first
             one as fast as on the map in the original. Before, it swung back from the guard as if it were a new attack.
  skills     the battle scene's own special attacks (arca1 ..) in place of the map motions, for every figure that has one:
             on the unit's tile, with the hit, the lights and the sounds of the map at the matching moments. The map
             motion swings arms through capes it knows nothing of. MAP_SKILLS keeps the map's (then spin, soft_ends, glide).
  aside      the Myrmidons step further to the side when they dodge: a lance went through their legs, as on the map.

  python tools/mods/battle_specials.py <motions> --files <files> [--only key,..]

Pure Python, no packages. Game data: never commit the output.
"""
import argparse
import math
import os
import re

import battle_retarget as br
import battle_stances as st
import battle_attacks as ba
from battle_retarget import gmodel, isbin
import lz10

START, END = 8, 26                                     # frames the change takes
SPIN = ("knight3_f~", "knight3_j~", "knight3_o", "knight3_s")   # the Silver Knights: their hand is made for the bow


def quat(m):
    t = m[0][0] + m[1][1] + m[2][2]
    if t > 0:
        s = 2 * math.sqrt(t + 1)
        return [s / 4, (m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s]
    i = max(range(3), key=lambda x: m[x][x])
    j, k = (i + 1) % 3, (i + 2) % 3
    s = 2 * math.sqrt(max(1e-12, 1 + m[i][i] - m[j][j] - m[k][k]))
    q = [(m[k][j] - m[j][k]) / s, 0.0, 0.0, 0.0]
    q[1 + i], q[1 + j], q[1 + k] = s / 4, (m[j][i] + m[i][j]) / s, (m[k][i] + m[i][k]) / s
    return q


def between(a, b, f):
    """the rotation that is f of the way from a to b"""
    p, q = quat(a), quat(b)
    d = sum(x * y for x, y in zip(p, q))
    if d < 0:
        q, d = [-x for x in q], -d
    o = math.acos(min(1.0, d))
    u, v = (1 - f, f) if o < 1e-3 else (math.sin((1 - f) * o) / math.sin(o), math.sin(f * o) / math.sin(o))
    w, x, y, z = (u * i + v * j for i, j in zip(p, q))
    n = math.sqrt(w * w + x * x + y * y + z * z)
    w, x, y, z = w / n, x / n, y / n, z / n
    return [[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)],
            [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)],
            [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]]


def write(a, fl, ch):
    return br.sort_tracks(br.write_ga(a, [(i, fl[i], {k: (br.unwrap(x) if 3 <= k < 6 else x) for k, x in c.items()})
                                          for i, c in sorted(ch.items())], a.start_frame, a.end_frame))


def spin(bs, raw, ms, map_raw):
    """raw with the weapon pointing where the map model's points (as far from the first frame as there)"""
    at, mt = ({x.name: x.index for x in s.nodes} for s in (bs, ms))
    nodes = [mt[n] for n in br.WEAPON_NODES if n in mt]
    a, m = gmodel.GAnim(raw), gmodel.GAnim(map_raw)
    if not nodes or "_r_hand_" not in at or (a.start_frame, a.end_frame) != (m.start_frame, m.end_frame):
        return raw
    hand = at["_r_hand_"]
    frames = range(a.start_frame, a.end_frame + 1)
    mine = [bs.world_matrices(a.sample(t)) for t in frames]
    its = [br.map_world(ms, m.sample(t)) for t in frames]
    best = None
    for k in nodes:   # (the map model carries all its weapons; those not in use turn as they like)
        fixed = br.mul(br.tr(br.rot(its[0][k])), br.rot(mine[0][hand]))
        want = [br.mul(br.rot(w[k]), fixed) for w in its]
        off = max(math.acos(max(-1.0, min(1.0, sum(r[x][2] * w[hand][x][2] for x in range(3))))) for r, w in zip(want, mine))
        if best is None or off < best[0]:
            best = (off, want)
    if best[0] < math.radians(30):
        return raw
    fl, ch = a.channels(a.start_frame, a.end_frame)
    fl[hand] = fl.get(hand, 0) | 0x10
    up = bs.nodes[hand].parent
    out = [br.track_euler(bs.nodes[hand], br.mul(br.tr(br.rot(w[up])), r)) for r, w in zip(best[1], mine)]
    for x in range(3):
        ch.setdefault(hand, {})[3 + x] = [e[x] for e in out]
    return write(a, fl, ch)


def mix(bs, fl, ch, n, todo, its):
    """joints of a clip (flags fl, channels ch, n frames) led over to those of another one (its: channels); todo: [(frame,
    share of the other one, its frame)]"""
    for i in set(ch) | set(its):
        mine, other = ch.get(i, {}), its.get(i, {})
        rest = bs.nodes[i].values
        turn, move = any(k in mine or k in other for k in (3, 4, 5)), any(k in mine or k in other for k in (6, 7, 8))
        if not turn and not move:
            continue
        c = ch.setdefault(i, {})
        fl[i] = fl.get(i, 0) | (0x10 if turn else 0) | (0x20 if move else 0)
        for k in ((3, 4, 5) if turn else ()) + ((6, 7, 8) if move else ()):
            c[k] = list(c.get(k) or [rest[k]] * n)
        for t, f, q in todo:
            if turn:
                u, v = [c[k][t] for k in (3, 4, 5)], [other[k][q] if k in other else rest[k] for k in (3, 4, 5)]
                if u != v:
                    for k, x in enumerate(br.euler_xyz(between(turn_m(u), turn_m(v), f))):
                        c[3 + k][t] = x
            for k in (6, 7, 8) if move else ():
                c[k][t] += ((other[k][q] if k in other else rest[k]) - c[k][t]) * f


ASIDE = {"sworder1": 1.9, "sworder1_e": 1.8}   # as far as the later classes, still on their tile


def aside(bs, raw, f):
    c = ba.Clip(raw, bs)
    c.an.has_events = 0
    hip = next(x.index for x in bs.nodes if x.name == "Hips")
    x = [br.pos(w[hip])[0] for w in c.world]
    ba.shifted(c, [[(v - x[0]) * (f - 1), 0.0, 0.0] for v in x], ba.carriers(c, None))
    return put(c)


SOON, LATE = 24, 50      # the second hit comes this many frames after the first at least / at most


def hits(raw):
    """(hit, frame from which the second attack follows, first frame)"""
    ev = st.event_sets(raw)
    return ba.anchor(ev)[0], next((f for f, e in ev if any(i == 5 for i, _ in e)), None), gmodel.GAnim(raw).start_frame


def put(c, start=0):
    out = bytearray(br.write_ga(c.an, [(i, c.fl[i], {k: (br.unwrap(x) if 3 <= k < 6 else x) for k, x in h.items()}) for i, h in sorted(c.ch.items())], start, start + c.n - 1))
    new = {}
    for f, ev in c.own:
        new.setdefault(start + min(c.n - 1, f), []).extend(ev)
    ba.put_events(out, new)
    return bytes(out)


def follow(bs, one, two, map_one, map_two, scale, flier):
    """(first strike, second strike) so that the second follows the first at the pace of the map motions"""
    (h, go, _), (k, _, s) = hits(map_one), hits(map_two)
    (h1, c1, _), (h2, _, s2) = hits(one), hits(two)
    if None in (h1, c1, h2):
        return None
    pace = min(LATE, max(SOON, go - h + k - s)) if None not in (h, go, k) else 30
    if c1 - h1 + h2 - s2 <= pace + 8:
        return None
    a, b = ba.Clip(one, bs), ba.Clip(two, bs)
    a.an.has_events = b.an.has_events = 0
    hip = next(x.index for x in bs.nodes if x.name in ("Hips", "_waist"))
    hand = next(x.index for x in bs.nodes if x.name == "_r_hand_")
    body = [x.index for x in bs.nodes if re.search(r"Spine|Arm$|Hand$|Leg$|Foot$|Head$", x.name)]

    def look(w):
        o = br.pos(w[hip])
        p = [add(br.pos(w[i]), o) for i in body]
        return p + [add([w[hand][x][3] + w[hand][x][2] * far for x in range(3)], o) for far in (3.0, 6.0, 6.0)]
    add = lambda u, v: [(u[0] - v[0]) * scale, (u[1] - v[1]) * scale, (u[2] - v[2]) * scale]  # noqa: E731
    first = {t: look(a.world[t]) for t in range(h1 + 4, min(a.n - 12, h1 + 31))}
    second = {u: look(b.world[u]) for u in range(max(0, h2 - 48), max(1, h2 - 9))}
    best = None
    for t, p in first.items():
        for u, q in second.items():
            time = t - h1 + (h2 - u)
            off = sum(math.dist(x, y) for x, y in zip(p, q)) / len(p) + (0.12 * (time - pace) if time > pace else 0.05 * (pace - time))
            if best is None or off < best[0]:
                best = (off, t, u)
    if best is None:
        return None
    _, t, u = best
    b.own = [(f, [x for x in ev if f >= u or x[0] in (3, 4, 6)]) for f, ev in b.own]
    b.own = [(f, ev) for f, ev in b.own if ev]
    b.retime([float(x) for x in range(u, b.n)])
    hit = h2 - u
    if flier:   # he stays at the enemy: from where the first strike leaves him to the place of the second hit
        o, e = br.pos(a.world[t][hip]), br.pos(b.world[hit][hip])
        way = []
        for x in range(b.n):
            v, p = min(1.0, x / float(hit)), br.pos(b.world[x][hip])
            back = 1.5 / scale * math.sin(math.pi * v)
            way.append([o[0] + (e[0] - o[0]) * v - p[0], 0.0, o[2] + (e[2] - o[2]) * v - back - p[2]] if x < hit else [0.0] * 3)
        ba.shifted(b, way, ba.carriers(b, None))
    n = min(12, hit - 3)
    mix(bs, b.fl, b.ch, b.n, [(x, 1 - ba.ease((x + 1) / float(n + 1)), min(a.n - 1, t + x)) for x in range(n)], {i: {k: v for k, v in c.items() if k > 2} for i, c in a.ch.items() if bs.nodes[i].name != "_cam_"})
    a.own = [(f, [x for x in ev if x[0] != 5]) for f, ev in a.own] + [(t, [(5, 0)])]
    a.own = [(f, ev) for f, ev in a.own if ev]
    return put(a), put(b)


# the figures that keep the map's own motion for their special attack: beasts and birds (Roar, Rend, Savage, Tear), Volke (Lethality)
MAP_SKILLS = ("bea_", "bird_", "thief3_v")
# Ike moves like in the battle scene in everything it has a motion for: standing, hurt, dodging, hit, dying (the stances,
# the run and the attacks come from battle_stances.py and battle_attacks.py). The map's motions stay for walking in
# scenes, going up and down, shoving, parried blows and the scenes' own poses
WHOLE = ("lord2", "lord3")
# ... but for his sword as Vanguard: he stands with Ragnell across his shoulders, as on the map (review of 2027-01-02). Cape,
# legs and body stay the battle scene's, the arm named here comes from the map motion, seen from the chest
ON_SHOULDER = {("lord3", "sw"): "RightShoulder"}
CLIPS = {"wait": "pois", "poise": "pois", "twait": "tpoi", "avoid": "dog1", "damage": "dam1", "dead": "dead"}
# The map's thieves guard with the left hand before the face: dodging, being hit and dying began and ended like that (review of
# 2027-01-02). These come from the battle scene. Their dodge leaps back 20 units and stays there: here DODGE, and home
# while they get up
GUARDED, DODGE, UP_FROM, UP_N = re.compile("thief"), 4.5, 22, 26
HOME_FROM, HOME_N = 44, 26   # dodge: from this frame on he comes back to his place, in so many frames
# Bane and Lethality: the battle scene runs on through the enemy, on the map that is a run through him on the spot. Up to
# the crouch (after the play with the dagger) it is the battle scene's, then the map motion leaps out of its own crouch.
# key: {arc file: (frame of the battle scene, frame of the map motion it goes over into)}
HEADS = {"thief3_s": {"arc_1.ga": (240, 8)}, "thief3_h": {"arc_1.ga": (240, 8)}}
# the battle scene has more room: weapons went through the enemy (he stands at about 17) and a field beyond. The unit stands
# further back, so that the point goes no further than this at any blow. Length of the weapon in the hand by its kind
REACH, LENGTH = 19.5, {"sp": 8.1, "sw": 6.3, "ax": 6.2, "kn": 3.3, "rd": 9.9}
LONG = {("lord3", "sw"): 9.9, ("armor_2hi", "sw"): 11.4, ("armor_2hi", "sp"): 13.0, ("zelgius", "sw"): 7.1}   # Ragnell and Alondite in their size on the map
# the highest jumps of the battle scene (over three fields) left the picture of the map: Deadeye and the flip of Astra go
# this far up (a field is about 17; the flip needs room for the head)
LEAP = {"archer3": 20.0, "sworder3": 22.0}
BANE = 42.0   # the leap of Bane (the map's own) only a little lower, it was 62
SKILL_WEAPONS = {}   # skill_weapons of the game files


def skill_weapons(files, kinds="arc"):
    """{folder: {arc file: weapons}} (kinds: of other motions, a pattern) from the table by which the game picks the map motions (FE10AnimData)"""
    an = isbin.ISBin(lz10.load(os.path.join(files, "FE10Anim.cms")))
    d, got = an.data, {}
    u = lambda o: int.from_bytes(d[o:o + 4], "big")  # noqa: E731
    s = lambda o: d[u(o):d.index(b"\0", u(o))].decode("cp932", "replace") if o in an.pointer_set and u(o) < len(d) else ""  # noqa: E731
    weapon = [s(an.labels["FE10AnimWeapon"] + 8 + 8 * i) for i in range(9)]
    motion = [s(an.labels["FE10AnimMotion"] + 8 + 12 * i) for i in range(48)]
    for p in sorted(an.pointer_set):
        if p + 0x14 > len(d) or p + 0x10 not in an.pointer_set or not s(p).startswith("AID_"):
            continue
        r = u(p + 0x10)
        for i, w in enumerate(weapon):
            for k, m in enumerate(motion):
                v = d[r + 0x18 + 0x30 * i + k]
                if v and re.match(kinds, m):
                    got.setdefault(s(r), {}).setdefault("%s_%d.ga" % (m, v), set()).add(w)
    return got


def with_arm(bs, raw, map_raw, top):
    """raw with the joint top and all below it held as in the first frame of map_raw (they hang on the chest, which breathes)"""
    a, b = gmodel.GAnim(raw), gmodel.GAnim(map_raw)
    s, e = a.start_frame, a.end_frame
    fl, ch = a.channels(s, e)
    fm, cm = b.channels(b.start_frame, b.end_frame)
    arm = {x.index for x in bs.nodes if x.name == top}
    for x in bs.nodes:   # parents first
        if x.parent in arm:
            arm.add(x.index)
    for i in arm & set(cm):
        fl[i] = fl.get(i, 0) | fm[i]
        ch.setdefault(i, {}).update({k: [v[0]] * (e - s + 1) for k, v in cm[i].items() if k > 2})
    return br.sort_tracks(br.write_ga(a, [(i, fl[i], {k: (br.unwrap(x) if 3 <= k < 6 else x) for k, x in c.items()}) for i, c in sorted(ch.items())], s, e))


def whole(files, motions, key, zu, scale, bs):
    """the battle scene's motions in place of the map's (WHOLE)"""
    folder, done = re.sub("~.*", "", key), []
    od = os.path.join(motions, key)
    scales = st.fixed_scales(os.path.join(od, "wait_1.ga"))
    hip = next(x.index for x in bs.nodes if x.name in ("Hips", "_waist"))
    thief = GUARDED.match(key)
    for x, weapons in sorted(skill_weapons(files, "(%s)$" % "|".join(("avoid", "damage", "dead") if thief else CLIPS)).get(folder, {}).items()):
        kind = x.split("_")[0]
        w = next((w for w in ("sw", "ax", "ha", "no") if w in weapons and st.clip(files, zu, w, CLIPS[kind])), None)
        if thief:
            w = "kn" if st.clip(files, zu, "kn", CLIPS[kind]) else None
        if not w or not os.path.exists(os.path.join(od, x)):
            continue
        raw, map_raw = st.clip(files, zu, w, CLIPS[kind]), st.map_clip(files, folder, x)
        if kind == "wait" and (key, w) in ON_SHOULDER:
            top = ON_SHOULDER[key, w]
            with open(os.path.join(od, x), "rb") as f:
                own = f.read()   # (the retargeter's)
            raw = with_arm(bs, raw, own, top)
            for stand in ("bat_stand_any.ga", "bat_stand_ms.ga"):   # what he stands in with the sword
                with open(os.path.join(od, stand), "rb") as f:
                    got = with_arm(bs, f.read(), own, top)
                with open(os.path.join(od, stand), "wb") as f:
                    f.write(got)
        if key in st.KNIFE_BACK:
            raw = st.knife_back(bs, raw)
        c = ba.Clip(raw, bs)
        if kind == "avoid" and thief:
            z = [br.pos(m[hip])[2] for m in c.world]
            g = gmodel.GAnim(st.clip(files, zu, w, "pois"))
            home = br.pos(bs.world_matrices(g.sample(g.start_frame))[hip])[2]
            share = DODGE / scale / (z[0] - min(z))
            ba.shifted(c, [(0.0, 0.0, (share - 1.0) * (q - z[0]) + ba.ease(min(1.0, max(0.0, (t - UP_FROM) / float(UP_N)))) * (home - z[0] - share * (z[-1] - z[0])))
                           for t, q in enumerate(z)], ba.carriers(c, None))
        elif kind == "avoid":   # the battle scene's goes back further than a tile, and he stays there
            g = ba.Clip(st.clip(files, zu, w, "pois"), bs)
            far = lambda ws: min(br.pos(m[hip])[2] for m in ws) - br.pos(ws[0][hip])[2]  # noqa: E731
            share = min(1.0, far(ba.Clip(open(os.path.join(od, x), "rb").read(), bs).world) / far(c.world))
            z0 = br.pos(c.world[0][hip])[2]
            ba.shifted(c, [(0.0, 0.0, (share - 1.0) * (br.pos(m[hip])[2] - z0)) for m in c.world], ba.carriers(c, None))
            n = HOME_FROM + HOME_N
            for i, h in c.ch.items():
                for k, v in h.items():
                    v += [v[-1]] * (n + 1 - len(v))
                    to = g.ch.get(i, {}).get(k, [bs.nodes[i].local_matrix()[k - 6][3]] if k >= 6 else None)
                    if to is None:
                        continue
                    for t in range(HOME_FROM, n + 1):
                        u, q = ba.ease((t - HOME_FROM) / float(HOME_N)), to[0]
                        if 3 <= k < 6:
                            q = v[t] + (q - v[t] + 180.0) % 360.0 - 180.0
                        v[t] += (q - v[t]) * u
                    del v[n + 1:]
            c.n = n + 1
        new = {}
        for f, ev in st.event_sets(map_raw):   # what the game waits for
            keep = [q for q in ev if q[0] < ba.SOUND and q[0] != ba.STEP]
            if keep:
                new.setdefault(min(c.n - 1, f), []).extend(keep)
        for f, ev in c.own:   # steps and sounds of the battle scene
            keep = [(i, 0) for i, _ in ev if i >= ba.SOUND or i == ba.STEP]
            if keep and f < c.n:
                new.setdefault(f, []).extend(keep)
        mute = gmodel.GAnim(raw)
        mute.has_events = 0
        out = bytearray(br.write_ga(mute, [(i, c.fl[i], {k: (br.unwrap(v) if 3 <= k < 6 else v) for k, v in h.items()}) for i, h in sorted(c.ch.items())], 0, c.n - 1))
        if new:
            ba.put_events(out, new)
        out = br.sort_tracks(st.with_scales(bytes(out), scales))
        gmodel.GAnim(out)   # parses
        with open(os.path.join(od, x), "wb") as f:
            f.write(out)
        done.append(x[:-3])
    return done


def scene_skills(files, motions, key, zu, scale, bs, arcs):
    """{arc file: data}: the special attacks of the battle scene (arca1.., some are made of up to five parts that the
    game plays one after the other) on the unit's own tile, with the map motion's events"""
    folder, out = re.sub("~.*", "", key), {}
    flier = key.startswith(("d_knight", "p_kn", "erincia_p"))
    hip = next(x.index for x in bs.nodes if x.name in ("Hips", "_waist"))
    groups = {}
    for x, weapons in sorted(SKILL_WEAPONS[folder].items()):
        part = int(re.match(r"arc(\d*)_", x)[1] or 1)
        paks = ("mg", "cr", "br") if "no" in weapons else ("sw", "kn") if "sw" in weapons else tuple(sorted(weapons))
        for w in paks:
            raw = st.clip(files, zu, w, "arca%d" % part)
            if raw and x in arcs:
                groups.setdefault(w, {})[part] = (x, raw)
                break
    scales = st.fixed_scales(os.path.join(motions, key, "wait_1.ga"))
    for w, parts in groups.items():
        g = gmodel.GAnim(st.clip(files, zu, w, "pois"))
        home = br.pos(bs.world_matrices(g.sample(g.start_frame))[hip])
        todo = [parts[i] for i in sorted(parts)]
        maps = [st.map_clip(files, folder, x) for x, _ in todo]
        point = (LONG.get((key, w), LENGTH[w]), REACH) if w in LENGTH else None
        if len(todo) == 1:
            reach = ba.map_reach(os.path.join(motions, key), "arc", "arca1", bs, scale) if flier else None
            got = [ba.attack(todo[0][1], maps[0], bs, scale, w == "bw", home, flier, reach, fly=w == "bw", steady=ba.STEADY.get(key), skill=True, point=point, leap=LEAP.get(re.sub(r"_.*", "", key)), clear=key.startswith("fighter3"), walk=w != "kn",
                             early=w == "bw" and key.startswith("knight"))]   # (Sol: first three seconds of play with the bow, the arrow was missed there)
        else:
            got = in_parts(bs, [raw for _, raw in todo], maps, scale, home, ba.STEADY.get(key), point, LEAP.get(re.sub(r"_.*", "", key)))
        if key in AETHER and len(got) == 2:
            got = aether(bs, *got, scale)
        for (x, _), data in zip(todo, got):
            if data:
                if key in st.KNIFE_BACK:
                    data = st.knife_back(bs, data)
                data = st.cloth_off(key, bs, st.cloth_in(key, bs, data, "bat_att1"), 0)
                out[x] = br.sort_tracks(st.with_scales(data, {i: v for i, v in scales.items() if bs.nodes[i].name != "_cam_"}))
                gmodel.GAnim(out[x])   # parses
    return out


def headed(bs, head, tail, cut, into, scale):
    """the frames of head up to cut, then those of tail from into on, with tail's events"""
    a, b = ba.Clip(head, bs), ba.Clip(tail, bs)
    steps = [(f, [x for x in ev if x[0] == ba.STEP or x[0] >= ba.SOUND]) for f, ev in a.own if f < cut - 6]
    own = steps + [(max(0, f - into + cut), ev) for f, ev in b.own]
    b.an.has_events = 0
    n = cut + b.n - into
    ch, fl = {}, {}
    for i in set(a.ch) | set(b.ch):
        fl[i] = a.fl.get(i, 0) | b.fl.get(i, 0)
        for k in set(a.ch.get(i, {})) | set(b.ch.get(i, {})):
            x, y = (list(c.ch.get(i, {}).get(k) or [bs.nodes[i].values[k]] * c.n) for c in (a, b))
            d = 360.0 * round((x[cut - 1] - y[into]) / 360.0) if 3 <= k < 6 else 0.0
            ch.setdefault(i, {})[k] = x[:cut] + [v + d for v in y[into:]]
    soft = 16
    pose = {i: {k: v for k, v in c.items() if k > 2} for i, c in b.ch.items() if bs.nodes[i].name != "_cam_"}
    mix(bs, fl, ch, n, [(cut - soft + x, ba.ease((x + 1) / float(soft + 1)), into) for x in range(soft)], pose)
    b.ch, b.fl, b.n, b.own = ch, fl, n, [(f, ev) for f, ev in own if ev]
    b.worlds()
    ba.lower(b, scale, BANE, ba.carriers(b, next((x.index for x in bs.nodes if x.name == "_cam_"), None)))
    return put(b)


def in_parts(bs, raws, maps, scale, home, steady, point, leap=None):
    """Astra, Aether: the next part starts at the event 5 of the one before. All parts are put on the tile as one motion,
    so that nothing jumps in between; what follows after event 5 (the enemy is down) leads back to the unit's place"""
    clips = [ba.Clip(raw, bs) for raw in raws]
    hip = next(x.index for x in bs.nodes if x.name in ("Hips", "_waist"))
    cut = [next((f for f, ev in c.own if any(i == 5 for i, _ in ev)), c.n) for c in clips[:-1]] + [clips[-1].n]
    start = [sum(cut[:i]) for i in range(len(cut))]
    for p, c, e in zip(clips, clips[1:], cut):   # (in Astra every part has its own origin)
        x, y = br.pos(p.world[min(e, p.n - 1)][hip]), br.pos(c.world[0][hip])
        ba.shifted(c, [(x[0] - y[0], 0.0, x[2] - y[2])] * c.n, ba.carriers(c, None))
    if leap:   # (every part on its own: the last frames of the part with the flip are on the ground again)
        for c in clips:
            ba.lower(c, scale, leap, ba.carriers(c, None))
    whole = ba.Clip(raws[0], bs)
    joints = {(i, k) for c in clips for i, h in c.ch.items() for k in h}
    whole.ch, whole.fl = {}, {}
    for i, k in joints:
        line = []
        for c, e in zip(clips, cut):
            x = list(c.ch.get(i, {}).get(k) or [bs.nodes[i].values[k]] * c.n)[:e]
            if 3 <= k < 6 and line:
                d = 360.0 * round((line[-1] - x[0]) / 360.0)
                x = [v + d for v in x]
            line += x
        whole.ch.setdefault(i, {})[k] = line
    for c in clips:
        for i, f in c.fl.items():
            whole.fl[i] = whole.fl.get(i, 0) | f
    whole.an.has_events = 0
    whole.n = sum(cut)
    whole.own = [(f + a, ev) for c, a, e in zip(clips, start, cut) for f, ev in c.own if f < e]
    whole.worlds()
    c, shift = ba.attack(put(whole), maps[0], bs, scale, False, home, False, None, steady=steady, skill=True, joined=True, point=point)
    out = []
    for p, a, e, raw, m in zip(clips[:-1], start, cut, raws, maps):
        way = [[(br.pos(w[hip])[k] - home[k]) * scale for k in (0, 2)] for w in p.world]
        move = [list(shift[a + min(t, e - 1)]) for t in range(p.n)]
        for t in range(e, p.n):
            f = ba.ease((t - e + 1) / float(p.n - e))
            move[t] = [q * (1 - f) - way[-1][k] * f for k, q in enumerate(move[t])]
        ba.shifted(p, [(q[0] / scale, 0.0, q[1] / scale) for q in move], ba.carriers(p, None))
        ba.last_blow(p)
        out.append(ba.finish(p, raw, m, False, None, e, False, True))
    a = start[-1]
    last = ba.Clip(raws[-1], bs)
    last.fl, last.n = dict(c.fl), c.n - a
    last.ch = {i: {k: x[a:] for k, x in h.items()} for i, h in c.ch.items()}
    last.own = [(f - a, ev) for f, ev in c.own if f >= a]
    last.worlds()
    ba.last_blow(last)
    return out + [ba.finish(last, raws[-1], maps[-1], False, None, last.n - 2, False, True)]


# Transformed laguz (review of 2027-01-02, Volug): they are longer than the map's figures, so their leap ended with the head
# behind the enemy. Nothing of them gets further than DEEP (the enemy stands at 17): the leap is that much shorter. Only the
# way through the air changes, evenly over the first FLIGHT in front of where they wait, so no paw slides
DEEP, FLIGHT = 18.5, 10.0


def shorter(bs, mo, raw, home, scale):
    c = ba.Clip(raw, bs)
    hip = next(x.index for x in bs.nodes if x.name in ("Hips", "_waist"))
    vs = list(mo.envelope.vertices.values()) if isinstance(mo.envelope.vertices, dict) else list(mo.envelope.vertices)
    vs, far, at = vs[::max(1, len(vs) // 400)], 0.0, 0
    for t in range(0, c.n, 2):
        m = {i: gmodel.mat_mul(c.world[t][i], bs.nodes[i].inv_bind) for i in mo.envelope.bone_nodes()}
        far, at = max((far, at), (max(gmodel.mat_apply(mo.envelope.blend_matrix(v["influences"], m), v["pos"])[2] for v in vs) * scale, t))
    if far <= DEEP + 0.5:
        return None
    c.an.has_events = 0
    z = [br.pos(w[hip])[2] * scale - home for w in c.world]
    way = min(FLIGHT, 0.95 * z[at])
    ba.shifted(c, [[0.0, 0.0, (DEEP - far) / scale * min(1.0, max(0.0, x / way))] for x in z], ba.carriers(c, None))
    return put(c, c.an.start_frame)


# Aether (review of 2027-01-02): after the blow from above he slid back to get room for the next one, and after that one he
# went over on his hands, head first, and bounced into the stance. In the battle scene that is the same, the camera hides
# it. On the map he turns where he crouches, the somersault happens in the air, and he lands on his feet in the crouch of
# the first part and gets up as he does there. Frames: the crouch of part 1 from the blow on, its frame he lands in; of
# part 2 the rise, the blow, the highest point, the landing
AETHER = ("lord3",)
CROUCH, LAND_IN, RISE, TOP, LAND, INTO = 117, 133, 18, 33, 60, 9


def aether(bs, one, two, scale):
    a, b = ba.Clip(one, bs), ba.Clip(two, bs)
    hip = next(x.index for x in bs.nodes if x.name == "Hips")
    at = lambda c, t: br.pos(c.world[t][hip])  # noqa: E731
    a.an.has_events = b.an.has_events = 0
    here = at(a, CROUCH + 1)
    cut = next(f for f, ev in a.own if any(i == 5 for i, _ in ev))
    way, d = [[0.0, 0.0, 0.0] for _ in range(a.n)], [0.0, 0.0]
    for t in range(CROUCH + 1, a.n):   # stays where he came down, then home
        if t <= cut:
            d = [here[k] - at(a, t)[k] for k in (0, 2)]
        f = 1 - ba.ease(max(0, t - LAND_IN) / float(a.n - 1 - LAND_IN))
        way[t] = [d[0] * f, 0.0, d[1] * f]
    ba.shifted(a, way, ba.carriers(a, None))
    high, down = at(b, TOP), at(a, LAND_IN)
    way = []
    for t in range(b.n):
        q, f = at(b, t), t - TOP
        if t <= RISE:
            way.append([here[0] - q[0], 0.0, here[2] - q[2]])
        elif t <= RISE + 5:   # in the air
            f, e = ba.ease((t - RISE) / 6.0), at(b, RISE + 6)
            way.append([here[k] + (e[k] - here[k]) * f - q[k] if k != 1 else 0.0 for k in range(3)])
        elif f <= 0:
            way.append([0.0, 0.0, 0.0])
        else:   # falls and comes down in the crouch
            f = min(1.0, f / float(LAND - TOP))
            way.append([h + (e - h) * g - x for h, e, x, g in zip(high, down, q, (f, f * f, f))])
    ba.shifted(b, way, ba.carriers(b, None))
    n = LAND + a.n - LAND_IN
    for h in b.ch.values():
        for v in h.values():
            v += [v[-1]] * (n - len(v))
            del v[n:]
    todo = [(t, ba.ease((t - LAND + INTO) / float(INTO)), LAND_IN) for t in range(LAND - INTO + 1, LAND)]
    mix(bs, b.fl, b.ch, n, todo + [(t, 1.0, LAND_IN + t - LAND) for t in range(LAND, n)], a.ch)
    b.n = n
    early = [(f, ev) for f, ev in b.own if f < TOP]
    late = [[i for i in ev if i[0] != 81] for f, ev in b.own if 44 < f < 50]   # the hands came down here: now the feet do
    b.own = early + [(LAND - 1, [i for ev in late for i in ev] + [(81, 0)]), (n - 2, [(ba.STEP, 0)])]
    return put(a), put(b)


# wyverns sink back from the blow (Stun): the way home takes longer and the change into the stance fills all of it
GLIDE = {"d_knight3_h": 70, "d_knight3_j": 70}


def glide(bs, raw, last):
    """the frames after the blow slower and slower, so that there are `last` of them"""
    c = ba.Clip(raw, bs)
    c.an.has_events = 0
    a = min(c.hit + 8, c.n - 20)
    left = c.n - 1 - a
    if left >= last:
        return raw
    k = last / float(left)   # (starts at the old speed and ends calmly)
    c.retime([float(t) for t in range(a)] + [a + left * (1 - (1 - i / float(last)) ** k) for i in range(last + 1)])
    return put(c)


def soft_ends(bs, raw, poises, stance, end=END, least=50):
    """raw with the ends that are a pose of the map stance (poises) led over into the battle stance"""
    a, b = gmodel.GAnim(raw), gmodel.GAnim(stance)
    s, e = a.start_frame, a.end_frame
    n, long_ = e - s + 1, b.end_frame - b.start_frame
    body = [x.index for x in bs.nodes if re.search(r"Hips|Spine|Arm$|Hand$|Leg$|Foot$", x.name)]

    def far(t):
        w = bs.world_matrices(a.sample(t))
        got = []
        for p in poises + [stance]:
            p = gmodel.GAnim(p)
            v = bs.world_matrices(p.sample(p.start_frame))
            got.append(max(math.dist(br.pos(w[i]), br.pos(v[i])) for i in body))
        return min(got)
    first, last = far(s) < 3.0, True   # (a later part of a chain, Astra, starts where the part before ended)
    if n < least or not (first or last):
        return raw
    fl, ch = a.channels(s, e)
    _, bch = b.channels(b.start_frame, b.end_frame)
    todo = []
    for t in range(n):
        f = max((1 - t / START) if first and t < START else 0.0, (1 - (n - 1 - t) / end) if last and n - 1 - t < end else 0.0)
        if f > 0:
            k = (-(n - 1 - t)) % long_ if n - 1 - t < end else t % long_   # the stance starts anew after the attack
            todo.append((t, f * f * (3 - 2 * f), k))
    mix(bs, fl, ch, n, todo, bch)
    return write(a, fl, ch)


def turn_m(e):
    """rotation of track values (degrees, x first)"""
    (a, b, c), (d, f, g) = ([fn(math.radians(x)) for x in e] for fn in (math.cos, math.sin))
    return [[b * c, d * f * c - a * g, a * f * c + d * g], [b * g, d * f * g + a * c, a * f * g - d * c], [-f, d * b, a * b]]


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("motions")
    ap.add_argument("--files", required=True)
    ap.add_argument("--only", help="comma list of folder keys")
    a = ap.parse_args(argv)
    weapon = {}
    SKILL_WEAPONS.update(skill_weapons(a.files))
    with open(os.path.join(a.motions, "units.txt"), encoding="utf-8") as f:
        for ln in f:
            m = re.match(r"([^=#]+)=[^:;]+:(\w\w)", ln)
            if m:
                weapon[m[1]] = m[2]
    for key, (zu, scale) in sorted(ba.plans(a.motions).items()):
        od = os.path.join(a.motions, key)
        if (a.only and key not in a.only.split(",")) or not os.path.isdir(od):
            continue
        names = sorted(os.listdir(od))
        arcs = [x for x in names if re.match(r"arc\d*_\d+\.ga$", x)]
        twice = [w for w in ("sw", "sp", "ax", "kn", "bw") if "bat_att1_%s.ga" % w in names and "bat_att2_%s.ga" % w in names]
        if not arcs and not twice and key not in ASIDE and not GUARDED.match(key) and not key.startswith(("bea_", "bird_")):
            continue
        read = lambda x: open(os.path.join(od, x), "rb").read()  # noqa: E731
        folder_name = re.sub("~.*", "", key)
        bs, folder, done = st.scene(a.files, "zu/" + zu), os.path.join(a.files, "ymu", folder_name), []
        for x in names if key in ASIDE else ():
            if re.match(r"avoid_\d+\.ga$", x):
                raw = aside(bs, read(x), ASIDE[key])
                gmodel.GAnim(raw)
                with open(os.path.join(od, x), "wb") as f:
                    f.write(raw)
                done.append(x + " further aside")
        for w in twice:
            pair = ["bat_att%d_%s.ga" % (i, w) for i in (1, 2)]
            maps = [st.map_clip(a.files, re.sub("~.*", "", key), x) for x in ("atk_1.ga", "atk2_1.ga")]
            got = all(maps) and follow(bs, read(pair[0]), read(pair[1]), *maps, scale, key.startswith(("d_knight", "p_kn", "erincia_p")))
            for x, raw in zip(pair, got or ()):
                gmodel.GAnim(raw)
                with open(os.path.join(od, x), "wb") as f:
                    f.write(raw)
            if got:
                done.append("double strike " + w)
        ms = None
        if key in SPIN and os.path.exists(os.path.join(folder, "pack.cmp")):
            ms = gmodel.GScene(br.open_pack(os.path.join(folder, "pack.cmp")).get("skeleton.g"))
        stance = next((x for x in ("bat_stand_any.ga", "bat_ready_%s.ga" % weapon.get(key)) if x in names), None)
        poises = [read(x) for x in names if re.match(r"poise_\d", x)]
        keep = key.startswith(MAP_SKILLS)
        scene = scene_skills(a.files, a.motions, key, zu, scale, bs, arcs) if folder_name in SKILL_WEAPONS and not keep else {}
        for x in arcs:
            raw = out = read(x)
            if x in scene:
                head = HEADS.get(key, {}).get(x)
                if head:
                    scene[x] = br.sort_tracks(headed(bs, scene[x], soft_ends(bs, raw, poises, read(stance)) if stance else raw, *head, scale))
                    gmodel.GAnim(scene[x])   # parses
                with open(os.path.join(od, x), "wb") as f:
                    f.write(scene[x])
                done.append(x[:-3] + (" (battle scene, then map)" if head else " (battle scene)"))
                continue   # (it starts and ends in the battle stance)
            if ms and os.path.exists(os.path.join(folder, x)):
                with open(os.path.join(folder, x), "rb") as f:
                    out = spin(bs, out, ms, f.read())
            turned = out is not raw
            if stance:
                if key in GLIDE:
                    out = soft_ends(bs, glide(bs, out, GLIDE[key]), poises, read(stance), GLIDE[key])
                else:
                    out = soft_ends(bs, out, poises, read(stance))
            if out is not raw:
                gmodel.GAnim(out)   # parses
                with open(os.path.join(od, x), "wb") as f:
                    f.write(out)
                done.append(x[:-3] + (" (weapon)" if turned else ""))
        if key.startswith(("bea_", "bird_")):
            mo, home = st.body(a.files, "zu/" + zu), None
            for x in [x for x in ("atk_1.ga", "atk2_1.ga") if x in names] + arcs:
                raw = read(x)
                if home is None:
                    w = bs.world_matrices(gmodel.GAnim(raw).sample(gmodel.GAnim(raw).start_frame))
                    home = br.pos(w[next(q.index for q in bs.nodes if q.name in ("Hips", "_waist"))])[2] * scale
                out = shorter(bs, mo, raw, home, scale)
                if out:
                    gmodel.GAnim(out)
                    with open(os.path.join(od, x), "wb") as f:
                        f.write(out)
                    done.append(x[:-3] + " shorter leap")
        for x in [x for x in names if GUARDED.match(key) and stance and re.match(r"flip2?_\d", x)]:   # (a parry, same end)
            out = soft_ends(bs, read(x), poises, read(stance), least=30)
            gmodel.GAnim(out)
            with open(os.path.join(od, x), "wb") as f:
                f.write(out)
            done.append(x[:-3])
        if key in WHOLE or GUARDED.match(key):
            done += whole(a.files, a.motions, key, zu, scale, bs)
        if done:
            print("%s special attacks: %s" % (key, ", ".join(done)), flush=True)


if __name__ == "__main__":
    main()
