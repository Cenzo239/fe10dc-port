"""Who joins (or changes army) in which chapter, read from the chapter scripts, and a check of
a bot run log against it.

    python3 tools/port/bot/joins.py                 # table: chapter -> joins / army moves
    python3 tools/port/bot/joins.py --check RUN.LOG # FE10_TRACE_DISPOS=1 run: every JoinRank
                                                    # group the run reached, and whether its
                                                    # units were spawned

Sources (orig/RFEE01/files):
  Scripts/C*.cmb   JoinRank("grp", layer) / Join(...)      -> dispos group members (zmap/<map>/dispos_n.bin)
                   UnitTransferToForceByPID("PID", force)  -> single army moves
                   TEAM_xxxx_*()                           -> army moves in Scripts/startup.cmb
Event functions (talk, visit) are marked "event": those joins depend on play, the rest happen
at chapter start or end. The script decompiler is tools/formats/cmb.py, groups tools/formats/dispos.py.
"""
import argparse
import json
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
FILES = os.path.join(ROOT, "orig", "RFEE01", "files")
CMB = os.path.join(ROOT, "tools", "formats", "cmb.py")
DISPOS = os.path.join(ROOT, "tools", "formats", "dispos.py")


def decompile(path):
    return subprocess.run([sys.executable, CMB, path], capture_output=True, text=True).stdout


def functions(src):
    """name -> (header line, body text)"""
    out = {}
    cur = None
    for line in src.splitlines():
        m = re.match(r"^(event\[[^\]]*\]\s*)?(\w+)\(.*\)\s*\{$", line)
        if m:
            cur = m.group(2)
            out[cur] = [line, []]
            continue
        if cur:
            if line == "}":
                cur = None
            else:
                out[cur][1].append(line)
    return {k: (v[0], "\n".join(v[1])) for k, v in out.items()}


_dispos_cache = {}


def group_members(group):
    """bmap0204_join -> [PID, ...] from the normal-difficulty placement file"""
    m = re.match(r"(bmap\d+)", group)
    if not m:
        return None
    path = os.path.join(FILES, "zmap", m.group(1), "dispos_n.bin")
    if path not in _dispos_cache:
        try:
            j = json.loads(subprocess.run([sys.executable, DISPOS, "--json", path], capture_output=True, text=True).stdout)
        except Exception:
            j = {"groups": []}
        _dispos_cache[path] = j
    for g in _dispos_cache[path]["groups"]:
        if g["name"] in (group, group + "_n"):
            return [u["pid"] for u in g["units"]]
    return None


def team_moves(startup_funcs, name):
    if name not in startup_funcs:
        return []
    body = startup_funcs[name][1]
    moves = re.findall(r"UnitTransferToForceALL\((\w+), (\w+)\)", body)
    pids = re.findall(r'"(PID_\w+)"', body)
    out = ["all of army %s -> %s" % (a, int(b, 0)) for a, b in moves]
    if pids:
        out.append("listed: " + " ".join(pids))
    return out


def table():
    startup = functions(decompile(os.path.join(FILES, "Scripts", "startup.cmb")))
    rows = []
    for f in sorted(os.listdir(os.path.join(FILES, "Scripts"))):
        if not re.match(r"C0[1-5]\d\d\w*\.cmb$", f):
            continue
        funcs = functions(decompile(os.path.join(FILES, "Scripts", f)))
        ev = []
        for name, (head, body) in funcs.items():
            kind = "event" if head.startswith("event[") and "flag_set" not in head else "start/end"
            for g, layer in re.findall(r'JoinRank\("(\w+)", (\w+)\)', body):
                ev.append((kind, "JoinRank %s -> %s" % (g, " ".join(group_members(g) or ["?"]))))
            for pid, force in re.findall(r'UnitTransferToForceByPID\("(PID_\w+)", (\w+)\)', body):
                ev.append((kind, "%s -> army %s" % (pid, int(force, 0))))
            for t in re.findall(r"\b(TEAM_\w+)\(\)", body):
                for m in team_moves(startup, t):
                    ev.append((kind, "%s: %s" % (t, m)))
        rows.append((f[:-4], ev))
    return rows


def check(log):
    """JoinRank groups reached in an FE10_TRACE_DISPOS run and their spawn lines"""
    groups = {}
    order = []
    cur = None
    for line in open(log, errors="replace"):
        m = re.match(r"fe10: dispos group (\S+) layer (\d+): (\w+)", line)
        if m:
            cur = m.group(1)
            if cur not in groups:
                order.append(cur)
            groups[cur] = {"found": m.group(3) == "found", "spawned": []}
            continue
        m = re.match(r"fe10: dispos (\S+) (\d+)/(\d+) .*person (\S+)", line)
        if m and m.group(1) in groups:
            groups[m.group(1)]["spawned"].append(m.group(4))
    bad = 0
    for g in order:
        base = re.sub(r"_[nhc]$", "", g)
        want = group_members(base) or []
        got = groups[g]
        ok = got["found"] and len(got["spawned"]) >= len(want)
        bad += not ok
        print("%-28s %s  %d of %d units (%s)" % (g, "ok " if ok else "BAD", len(got["spawned"]), len(want), " ".join(want)))
    return bad


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", help="run.log of an FE10_TRACE_DISPOS=1 run")
    a = ap.parse_args()
    if a.check:
        sys.exit(1 if check(a.check) else 0)
    for chap, ev in table():
        if not ev:
            continue
        print(chap)
        for kind, text in ev:
            print("   %-9s %s" % (kind, text))


if __name__ == "__main__":
    main()
