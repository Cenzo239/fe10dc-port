#!/usr/bin/env python3
"""Automated play test for the native port (build/port-gfx/fe10_host).

Plays scripted Wii Remote input into the game (FE10_AUTOPRESS), captures frames through
Aurora's readback (FE10_SHOT) and compares them with reference screenshots. The game is
deterministic per frame number (same input -> same image), so a scenario is just a list of
"press at frame F" and "capture at frame F" lines. See README.md next to this file.

  tools/port/playtest/playtest.py                  # run all scenarios, compare
  tools/port/playtest/playtest.py new_game         # one scenario
  tools/port/playtest/playtest.py --update         # accept the current images as references
  tools/port/playtest/playtest.py --explore 100 --until 6000 new_game
                                                   # capture every 100 frames (contact sheet)

Exit code 0 = all shots match, 1 = mismatch / crash / missing reference, 2 = usage error.
References live outside git (game screenshots must never be committed):
default <parent of the checkout>/private/playtest_refs, override with --refs or FE10_PLAYTEST_REFS.
"""
import argparse
import html
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import img  # noqa: E402

REPO = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
TOP = os.path.dirname(REPO)  # parent folder of the checkout

# KPAD core buttons (Wii Remote held sideways: 2 = confirm, 1 = cancel)
BUTTONS = {
    "LEFT": 0x1, "RIGHT": 0x2, "DOWN": 0x4, "UP": 0x8, "PLUS": 0x10,
    "2": 0x100, "1": 0x200, "B": 0x400, "A": 0x800, "MINUS": 0x1000, "HOME": 0x8000,
}
# "resume" in a scenario: PLUS (skip the movie), PLUS (title), 2 (Resume Chapter), 2 (slot).
# With a save template whose battle save sits in the player phase, the map is ready at about
# frame 2700 (prologue_pp1), instead of about 24500 when the prologue is replayed.
RESUME_PRESSES = [(830, 0x10), (1230, 0x10), (1600, 0x100), (2000, 0x100)]
DEFAULT_SCALE = 4        # compare at 1/4 resolution (box filter): ignores sub-pixel noise
DEFAULT_TOL = 24         # per-channel difference that counts a pixel as changed
DEFAULT_MAXBAD = 0.002   # fraction of changed pixels a shot may have


class Scenario:
    def __init__(self, path):
        self.path = path
        self.name = os.path.splitext(os.path.basename(path))[0]
        self.presses = []   # (frame, mask, hold)
        self.shots = []     # (frame, name, maxbad)
        self.end = None
        self.nand = None    # save template name (directory under --saves)
        for ln, line in enumerate(open(path), 1):
            t = line.split("#", 1)[0].split()
            if not t:
                continue
            where = f"{path}:{ln}"
            try:
                if t[0] == "press":
                    mask = 0
                    for b in t[2].split("+"):
                        mask |= BUTTONS[b.upper()] if b.upper() in BUTTONS else int(b, 0)
                    self.presses.append((int(t[1]), mask, int(t[3]) if len(t) > 3 else 10))
                elif t[0] == "shot":
                    self.shots.append((int(t[1]), t[2], float(t[3]) if len(t) > 3 else None))
                elif t[0] == "end":
                    self.end = int(t[1])
                elif t[0] == "nand":
                    self.nand = t[1]
                elif t[0] == "resume":
                    # title -> File Menu -> Resume Chapter -> the last used slot's battle save
                    self.presses += [(f, m, 5) for f, m in RESUME_PRESSES]
                else:
                    raise ValueError(f"unknown command {t[0]!r}")
            except (IndexError, KeyError, ValueError) as e:
                sys.exit(f"{where}: {e}")
        self.shots.sort()
        frames = [f for f, _, _ in self.shots]
        for a, b in zip(frames, frames[1:]):
            if b - a < 10:
                sys.exit(f"{path}: shots at {a} and {b} are closer than 10 frames "
                         "(one readback is in flight at a time)")
        names = [n for _, n, _ in self.shots]
        if len(set(names)) != len(names):
            sys.exit(f"{path}: duplicate shot names")

    def last_frame(self):
        return max([f for f, _, _ in self.shots] + [self.end or 0])


class GpuDuty:
    """The upscaler shares the GPU: its duty file goes to 0 while the game runs and back to
    the previous value afterwards."""

    def __init__(self, path):
        self.path, self.old = path, None

    def __enter__(self):
        if self.path and os.path.exists(self.path):
            self.old = open(self.path).read()
            open(self.path, "w").write("0\n")
        return self

    def __exit__(self, *a):
        if self.old is not None:
            open(self.path, "w").write(self.old)


HOST_MODS = os.path.expanduser("~/Library/Application Support/fe10_host/mods")
DEFAULT_MODS = "hd-textures,sharp-font"


def user_dir(args):
    """A user folder of the runner's own: no settings.ini (all defaults) and mods/ holding
    symlinks to the --mods packs from the player's mod folder, so the references do not
    depend on the player's settings. Returns None for --mods '' (use the normal user folder)."""
    if not args.mods:
        return None
    d = os.path.join(args.out, "user")
    mods = os.path.join(d, "mods")
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(mods)
    for m in args.mods.split(","):
        src = os.path.join(args.mods_from, m)
        if not os.path.isdir(src):
            sys.exit(f"mod {m} not found in {args.mods_from} (--mods / --mods-from)")
        os.symlink(src, os.path.join(mods, m))
    return d


def run_game(args, sc, outdir, shot_frames):
    """Start the port with the scenario's input; stop after the last capture.
    Returns (status, seconds, log path); status is 'ok', 'crash' or 'timeout'."""
    shotdir = os.path.join(outdir, "shots")
    nand = os.path.join(outdir, "nand")
    for d in (shotdir, nand):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    env = dict(os.environ)
    if sc.nand or args.nand:
        tmpl = os.path.join(args.saves, args.nand or sc.nand)
        if not os.path.exists(os.path.join(tmpl, "FE10_US.dat")):
            sys.exit(f"save template {tmpl} has no FE10_US.dat (see README.md, 'Start from a save')")
        env["FE10_NAND_TEMPLATE"] = tmpl    # the port copies it into the fresh NAND folder
    env.update({
        "FE10_NAND_DIR": nand,              # fresh save data every run (determinism)
        "FE10_SHOT": ",".join(map(str, shot_frames)),
        "FE10_SHOT_DIR": shotdir,
        "FE10_AUTOPRESS": ",".join(f"{f}:{m:#x}:{h}" for f, m, h in sc.presses) or "999999999:0",
    })
    env.setdefault("FE10_ASPECT", "stretch")  # screenshots keep the reference size
    if args.user_dir:
        env["FE10_USER_DIR"] = args.user_dir   # settings.ini + mods/ (see user_dir())
    if not args.sound:
        env["FE10_NO_SOUND"] = "1"
    if args.fast:
        env["FE10_FAST"] = "1"                 # fast forward: no waiting for the next retrace
        env["FE10_OFFSCREEN"] = "1"            # no window, nothing waits for the display
    if args.render_every > 1:
        env["FE10_RENDER_EVERY"] = str(args.render_every)   # draw only every Nth frame (shot frames always)
    for kv in args.env:
        k, _, v = kv.partition("=")
        env[k] = v
    log = os.path.join(outdir, "game.log")
    last = os.path.join(shotdir, f"shot_{shot_frames[-1]}.ppm")
    timeout = args.timeout or (max(shot_frames) / 30 + 60)
    t0 = time.time()
    with open(log, "wb") as lf:
        p = subprocess.Popen([args.bin, args.files], env=env, stdout=lf, stderr=subprocess.STDOUT,
                             cwd=outdir)
        status = "timeout"
        try:
            while time.time() - t0 < timeout:
                if p.poll() is not None:
                    status = "crash"
                    break
                if os.path.exists(last):
                    time.sleep(0.5)   # the PPM is written in one go; give it a moment
                    status = "ok"
                    break
                time.sleep(0.25)
        finally:
            if p.poll() is None:      # only ever our own child
                p.terminate()
                try:
                    p.wait(5)
                except subprocess.TimeoutExpired:
                    p.kill()
                    p.wait()
    return status, time.time() - t0, log


def crash_excerpt(log, n=18):
    lines = open(log, errors="replace").read().splitlines()
    for i, l in enumerate(lines):
        if "signal" in l and "backtrace" in l or "Assertion" in l or "abort" in l.lower():
            return "\n".join(lines[i:i + n])
    noise = ("used before init", "VIWaitForRetrace", "aurora frame", "wrote ")
    return "\n".join([l for l in lines if not any(x in l for x in noise)][-n:])


def compare(args, sc, outdir, refdir):
    results = []
    for frame, name, maxbad in sc.shots:
        maxbad = args.maxbad if maxbad is None else maxbad
        got_p = os.path.join(outdir, "shots", f"shot_{frame}.ppm")
        ref_p = os.path.join(refdir, f"{name}.ppm")
        r = {"frame": frame, "name": name, "maxbad": maxbad, "got": got_p, "ref": ref_p}
        if not os.path.exists(got_p):
            r["status"] = "NOSHOT"
        elif not os.path.exists(ref_p):
            r["status"] = "NOREF"
        else:
            a, b = img.read_ppm(got_p), img.read_ppm(ref_p)
            if (a.w, a.h) != (b.w, b.h):
                r["status"] = "SIZE"
                r["detail"] = f"{a.w}x{a.h}, reference {b.w}x{b.h}"
            else:
                sa, sb = img.downscale(a, args.scale), img.downscale(b, args.scale)
                mask = None
                mask_p = os.path.join(refdir, f"{name}.mask.pgm")
                if os.path.exists(mask_p) and not args.no_mask:
                    mw, mh, mask = img.read_pgm(mask_p)
                    if (mw, mh) != (sa.w, sa.h):
                        mask = None   # other --scale than at --update time
                mean, bad, heat = img.diff(sa, sb, args.tol, mask)
                r.update(mean=mean, bad=bad, status="OK" if bad <= maxbad else "DIFF")
                r["detail"] = f"{bad * 100:.2f}% changed (limit {maxbad * 100:.2f}%), mean {mean:.2f}"
                if mask:
                    r["detail"] += f", {sum(mask) * 100 / len(mask):.1f}% ignored"
                if r["status"] == "DIFF" or args.html_all:
                    r["heat"] = os.path.join(outdir, f"{name}.heat.png")
                    img.write_png(heat, r["heat"])
        results.append(r)
    return results


def update(args, sc, outdir, refdir, frames):
    """Run the scenario --runs times; the first run's shots become the references, pixels that
    differ between runs (animations not locked to the frame counter, such as the menu cursor
    emblem) become the shot's ignore mask <name>.mask.pgm (at compare scale, dilated)."""
    runs = []
    for k in range(args.runs):
        d = os.path.join(outdir, f"update{k}")
        os.makedirs(d, exist_ok=True)
        status, secs, log = run_game(args, sc, d, frames)
        print(f"  update run {k + 1}/{args.runs}: game {status} after {secs:.0f} s")
        if status != "ok":
            print("    " + crash_excerpt(log).replace("\n", "\n    "))
        runs.append(d)
    os.makedirs(refdir, exist_ok=True)
    results = []
    for frame, name, _ in sc.shots:
        paths = [os.path.join(d, "shots", f"shot_{frame}.ppm") for d in runs]
        r = {"frame": frame, "name": name}
        if not all(os.path.exists(p) for p in paths):
            r["status"] = "NOSHOT"
            results.append(r)
            continue
        ims = [img.downscale(img.read_ppm(p), args.scale) for p in paths]
        if len({(i.w, i.h) for i in ims}) != 1:
            r["status"], r["detail"] = "SIZE", "image size differs between runs"
            results.append(r)
            continue
        w, h = ims[0].w, ims[0].h
        m = bytearray(w * h)
        for other in ims[1:]:
            for i, v in enumerate(img.unstable(ims[0], other, args.tol)):
                m[i] |= v
        shutil.copyfile(paths[0], os.path.join(refdir, f"{name}.ppm"))
        mask_p = os.path.join(refdir, f"{name}.mask.pgm")
        if any(m):
            m = img.dilate(m, w, h, args.dilate)
            img.write_pgm(m, w, h, mask_p)
            r["detail"] = f"{sum(m) * 100 / len(m):.1f}% masked as unstable"
        elif os.path.exists(mask_p):
            os.remove(mask_p)
        r["status"] = "UPDATED"
        results.append(r)
    return results


def write_report(outdir, sc, status, secs, log, results, excerpt):
    def png_of(p, key, rr):
        if not p or not os.path.exists(p):
            return ""
        out = os.path.join(outdir, f"{rr['name']}.{key}.png")
        if p.endswith(".ppm"):
            img.write_png(img.downscale(img.read_ppm(p), 2), out)
        else:
            out = p
        return f'<img src="{html.escape(os.path.basename(out))}">'

    rows = []
    for r in results:
        rows.append(
            f"<tr class={r['status']}><td><b>{html.escape(r['name'])}</b><br>frame {r['frame']}<br>"
            f"{r['status']}<br>{html.escape(r.get('detail', ''))}</td>"
            f"<td>{png_of(r['ref'], 'ref', r)}</td><td>{png_of(r['got'], 'got', r)}</td>"
            f"<td>{png_of(r.get('heat'), 'heat', r)}</td></tr>")
    pre = f"<pre>{html.escape(excerpt)}</pre>" if excerpt else ""
    page = f"""<!doctype html><meta charset=utf-8><title>playtest {html.escape(sc.name)}</title>
<style>body{{font:13px system-ui;background:#222;color:#ddd}} img{{width:320px}}
td{{vertical-align:top;padding:4px}} .OK td:first-child{{color:#7c7}}
.DIFF td:first-child,.SIZE td:first-child,.NOSHOT td:first-child{{color:#f77}}
pre{{background:#111;padding:8px}}</style>
<h2>{html.escape(sc.name)}: game {status}, {secs:.0f} s</h2>{pre}
<table><tr><th></th><th>reference</th><th>this run</th><th>difference (red)</th></tr>
{''.join(rows)}</table><p>log: {html.escape(log)}</p>"""
    path = os.path.join(outdir, "report.html")
    open(path, "w").write(page)
    return path


def explore(args, sc, outdir):
    """Capture every N frames up to --until with the scenario's input; contact sheet."""
    frames = list(range(args.explore, args.until + 1, args.explore))
    status, secs, log = run_game(args, sc, outdir, frames)
    ims, got = [], []
    for f in frames:
        p = os.path.join(outdir, "shots", f"shot_{f}.ppm")
        if os.path.exists(p):
            ims.append(img.downscale(img.read_ppm(p), 8))
            got.append(f)
    # all images must have one size for the sheet; pad/crop to the first
    if ims:
        w, h = ims[0].w, ims[0].h
        fixed = []
        for im in ims:
            if (im.w, im.h) != (w, h):
                px = bytearray(w * h * 3)
                for y in range(min(h, im.h)):
                    n = min(w, im.w) * 3
                    px[y * w * 3:y * w * 3 + n] = im.px[y * im.w * 3:y * im.w * 3 + n]
                im = img.Img(w, h, px)
            fixed.append(im)
        sheet = os.path.join(outdir, "sheet.png")
        img.write_png(img.sheet(fixed, 8), sheet)
        print(f"{sc.name}: game {status} after {secs:.0f} s; {len(got)} frames "
              f"{got[0]}..{got[-1]} step {args.explore} (8 per row) -> {sheet}")
    else:
        print(f"{sc.name}: game {status}, no frames captured; log {log}")
    if status == "crash":
        print(crash_excerpt(log))
    return 0 if status == "ok" else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("scenarios", nargs="*", help="names or .scn paths (default: all in scenarios/)")
    ap.add_argument("--bin", default=os.path.join(REPO, "build", "port-gfx", "fe10_host"))
    ap.add_argument("--files", default=os.path.join(REPO, "orig", "RFEE01", "files"))
    ap.add_argument("--refs", default=os.environ.get("FE10_PLAYTEST_REFS",
                                                     os.path.join(TOP, "private", "playtest_refs")))
    ap.add_argument("--out", default=os.path.join(REPO, "build", "playtest"))
    ap.add_argument("--saves", default=os.environ.get("FE10_SAVES", os.path.join(TOP, "private", "saves")),
                    help="save templates (outside git), one folder per save with FE10_US.dat + banner.bin")
    ap.add_argument("--nand", metavar="NAME", help="start from this save template (overrides the scenario's nand)")
    ap.add_argument("--update", action="store_true",
                    help="store the shots as references (+ masks of pixels that vary between runs)")
    ap.add_argument("--runs", type=int, default=3, help="--update: runs used to find unstable pixels")
    ap.add_argument("--dilate", type=int, default=2, help="--update: grow the unstable mask (compare pixels)")
    ap.add_argument("--no-mask", action="store_true", help="ignore the unstable masks")
    ap.add_argument("--explore", type=int, metavar="N", help="capture every N frames instead")
    ap.add_argument("--until", type=int, help="last frame for --explore (default: scenario end + 600)")
    ap.add_argument("--scale", type=int, default=DEFAULT_SCALE)
    ap.add_argument("--tol", type=int, default=DEFAULT_TOL)
    ap.add_argument("--maxbad", type=float, default=DEFAULT_MAXBAD)
    ap.add_argument("--timeout", type=float, help="seconds per run (default frames/30 + 60)")
    ap.add_argument("--sound", action="store_true", help="leave sound on")
    ap.add_argument("--render-every", type=int, default=1, metavar="N",
                    help="draw only every Nth frame (FE10_RENDER_EVERY; capture frames are always drawn); "
                         "with --fast for long runs, see docs/port/P4_GFX.md 'Render skipping'")
    ap.add_argument("--fast", action="store_true",
                    help="fast forward without a window (FE10_FAST + FE10_OFFSCREEN): same frames, ~5-9x faster")
    ap.add_argument("--env", action="append", default=[], metavar="K=V", help="extra environment")
    ap.add_argument("--mods", default=os.environ.get("FE10_PLAYTEST_MODS", DEFAULT_MODS),
                    help="comma list of mods for the run's own user folder; '' = normal user folder")
    ap.add_argument("--mods-from", default=HOST_MODS, help="folder holding the mod packs")
    ap.add_argument("--html-all", action="store_true", help="heat maps for passing shots too")
    ap.add_argument("--gpu-duty", default=os.path.join(TOP, "upscale", "work", "gpu_duty.txt"),
                    help="upscaler duty file set to 0 during the run ('' = leave alone)")
    args = ap.parse_args()

    if not os.access(args.bin, os.X_OK):
        sys.exit(f"no binary {args.bin} (tools/port/host_build.sh --aurora ../deps/aurora)")
    if not os.path.isdir(args.files):
        sys.exit(f"no game files at {args.files}")
    args.user_dir = user_dir(args)
    scdir = os.path.join(HERE, "scenarios")
    paths = []
    for s in args.scenarios or sorted(x[:-4] for x in os.listdir(scdir) if x.endswith(".scn")):
        p = s if s.endswith(".scn") else os.path.join(scdir, s + ".scn")
        if not os.path.exists(p):
            sys.exit(f"no scenario {p}")
        paths.append(p)

    failed = 0
    with GpuDuty(args.gpu_duty):
        for p in paths:
            sc = Scenario(p)
            outdir = os.path.join(args.out, sc.name)
            os.makedirs(outdir, exist_ok=True)
            if args.explore:
                args.until = args.until or sc.last_frame() + 600
                failed += explore(args, sc, outdir)
                continue
            if not sc.shots:
                print(f"{sc.name}: no shots")
                continue
            frames = [f for f, _, _ in sc.shots]
            if sc.end and sc.end > frames[-1] + 10:
                frames.append(sc.end)    # survive to 'end' (crash check), not compared
            refdir = os.path.join(args.refs, sc.name)
            if args.update:
                results = update(args, sc, outdir, refdir, frames)
                bad = [r for r in results if r["status"] != "UPDATED"]
                failed += bool(bad)
                print(f"{'UPDATED' if not bad else 'FAIL'} {sc.name} -> {refdir}")
                for r in results:
                    print(f"  {r['status']:7} {r['frame']:6} {r['name']:28} {r.get('detail', '')}")
                continue
            status, secs, log = run_game(args, sc, outdir, frames)
            results = compare(args, sc, outdir, refdir)
            excerpt = crash_excerpt(log) if status != "ok" else ""
            report = write_report(outdir, sc, status, secs, log, results, excerpt)
            bad = [r for r in results if r["status"] not in ("OK", "UPDATED")]
            ok = status == "ok" and not bad
            failed += not ok
            print(f"{'PASS' if ok else 'FAIL'} {sc.name}: game {status} after {secs:.0f} s, "
                  f"{len(results) - len(bad)}/{len(results)} shots ok -> {report}")
            for r in results:
                print(f"  {r['status']:7} {r['frame']:6} {r['name']:28} {r.get('detail', '')}")
            if excerpt:
                print("  game log:\n    " + excerpt.replace("\n", "\n    "))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
