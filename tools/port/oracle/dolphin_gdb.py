#!/usr/bin/env python3
"""Scriptable RAM dumps from Dolphin through its GDB stub (docs/port/ORACLE.md).

usage: dolphin_gdb.py PORT CMDFILE

Dolphin.ini [General] GDBPort = PORT makes Dolphin wait for a debugger before the first
instruction. Start this right after Dolphin; it connects, then runs the lines appended to
CMDFILE (polled, so a shell or another script drives it while the game runs):
  cont                     resume emulation
  brk                      stop emulation (Ctrl-C)
  read ADDR LEN            print LEN bytes at ADDR (hex)
  write ADDR HEX           write bytes (e.g. the RNG state lbl_804CB5D0, see ORACLE.md)
  dump ADDR LEN PATH       write memory to PATH (unmapped tail is zero-filled)
  raw PACKET               send one GDB packet, print the reply
  trace OUT ADDR...|RNG    breakpoints (Dolphin -d), one line per hit to OUT, until 'untrace'
 watch OUT ADDR...         write watchpoints (1 byte each, Dolphin -d): 'pc lr stop-packet bytes' per hit,
                           until 'untrace' (e.g. a unit's hp +0x114 to find who writes it)
  bhook DIR ADDR           at each entry of ADDR and at its return: battle struct 0x803C8E80+0x1648,
                           0x803C8DA0+0xD0 and RNG to DIR/NNN_{in,out}.bin (compare with FE10_BHOOK)
  regs                     print the 'g' reply
MEM1: dump 80000000 1800000 mem1.raw; MEM2: dump 90000000 4000000 mem2.raw (the BATs map
MEM2 only up to 0x93400000, the rest is IOS memory and comes out as zeros).
Dolphin's stub stops listening when the connection closes, so this keeps running (and the
connection open) after errors; while CMDFILE.hold exists it also stays after it ends.
"""
import socket, sys, time, os

def cs(b): return sum(b) & 0xFF

class G:
    def __init__(s, port):
        for _ in range(600):
            try:
                s.s = socket.create_connection(('127.0.0.1', port)); break
            except OSError:
                time.sleep(0.5)
        s.s.settimeout(None)
        s.buf = b''
    def _recv(s):
        while True:
            i = s.buf.find(b'$')
            if i >= 0:
                j = s.buf.find(b'#', i)
                if j >= 0 and len(s.buf) >= j + 3:
                    data = s.buf[i + 1:j]
                    s.buf = s.buf[j + 3:]
                    s.s.sendall(b'+')
                    return data
            d = s.s.recv(65536)
            if not d: raise EOFError
            s.buf += d
    def drain(s):
        s.s.settimeout(0.2)
        try:
            while True:
                d = s.s.recv(65536)
                if not d: break
                s.buf += d
        except (socket.timeout, BlockingIOError):
            pass
        s.s.settimeout(None)
        while b'$' in s.buf and b'#' in s.buf[s.buf.find(b'$'):]:
            i = s.buf.find(b'$'); j = s.buf.find(b'#', i)
            if len(s.buf) < j + 3: break
            print('stale packet', s.buf[i:j + 3][:80], flush=True)
            s.buf = s.buf[j + 3:]
        s.buf = s.buf.replace(b'+', b'')
    def mem(s, a, n):
        for _ in range(2):
            r = s.cmd('m%x,%x' % (a, n))
            if len(r) == 2 * n:
                try: return bytes.fromhex(r.decode())
                except ValueError: pass
            print('bad m reply', hex(a), r[:40], flush=True)
            s.drain()
        raise RuntimeError('m failed')
    def cmd(s, c, reply=True):
        c = c.encode()
        s.s.sendall(b'$' + c + b'#%02x' % cs(c))
        if reply:
            r = s._recv()
            return r
    def drain_acks(s):
        s.buf = s.buf.replace(b'+', b'')

def main():
    port, cf = int(sys.argv[1]), sys.argv[2]
    global G0
    g = G0 = G(port)
    print('connected', flush=True)
    print('stop:', g.cmd('?'), flush=True)
    done = 0
    while True:
        lines = open(cf).read().splitlines() if os.path.exists(cf) else []
        for ln in lines[done:]:
            done += 1
            p = ln.split()
            if not p: continue
            t0 = time.time()
            try:
                run1(g, p, t0)
            except Exception as e:
                print('command failed', p, repr(e), flush=True)
        time.sleep(0.2)

def run1(g, p, t0):
            if p[0] == 'cont':
                g.cmd('c', reply=False); print('continued', flush=True)
            elif p[0] == 'brk':
                g.s.sendall(b'\x03'); print('break:', g._recv(), flush=True)
            elif p[0] == 'read':
                a, n = int(p[1], 16), int(p[2], 16)
                g.drain(); print('read', g.mem(a, n).hex(), flush=True)
            elif p[0] == 'dump':
                a, n, path = int(p[1], 16), int(p[2], 16), p[3]
                g.drain(); out = bytearray(); step = 0x800
                while len(out) < n:
                    k = min(step, n - len(out))
                    try:
                        out += g.mem(a + len(out), k)
                    except RuntimeError:
                        print('unmapped from', hex(a + len(out)), '-> zero fill', flush=True)
                        out += bytes(n - len(out))
                open(path, 'wb').write(out)
                print('dumped', path, len(out), '%.1fs' % (time.time() - t0), flush=True)
            elif p[0] == 'write':
                a, h = int(p[1], 16), p[2]
                g.drain(); print('write', p[1], h, g.cmd('M%x,%x:%s' % (a, len(h) // 2, h)), flush=True)
            elif p[0] == 'watch':
                watch(g, p[1], [int(x, 16) for x in p[2:]])
            elif p[0] == 'bhook':
                bhook(g, p[1], int(p[2], 16))
            elif p[0] == 'trace':
                trace(g, RNG if p[2:] == ['RNG'] else [int(x, 16) for x in p[2:]], p[1])
            elif p[0] == 'raw':
                g.drain(); print('raw', p[1], g.cmd(p[1])[:200], flush=True)
            elif p[0] == 'regs':
                print('regs', g.cmd('g')[:200], flush=True)

# trace: extra memory logged per hit, {pc: (offset from r3, length)}; the battle-stat
# functions get the BattleUnit stats block (+0x448: atk, hit?, ... as s16)
MEMAT = {0x8002FF14: (0x448, 0x18), 0x8002FB78: (0x448, 0x18), 0x8002FAB0: (0x448, 0x18), 0x8002F220: (0x448, 0x18),
         0x800785FC: (0, 12)}   # heap push fn_800785FC(name, size): the heap name

def _u32(g, a): return int.from_bytes(g.mem(a, 4), 'big')
def _ok(a): return 0x80000000 <= a < 0x93400000
def _heap(g, h):   # game heap header (rJ fn_800787E4.cpp): "HEAP", name[12], below, used, free, size
    if not _ok(h): return 'heap=%08x' % h
    b = g.mem(h, 0x20)
    return 'heap=%08x %s %s size=%x' % (h, b[:4].decode(errors='replace'), b[4:16].split(b'\0')[0].decode(errors='replace'), int.from_bytes(b[0x1C:0x20], 'big'))
def _mv_end(g, r3):   # fn_800FFC58(Mv*): unit +0x30, path +0x8C, v90 +0x90 (both freed here), block header at path-0x20
    unit, path, v90 = _u32(g, r3 + 0x30), _u32(g, r3 + 0x8C), _u32(g, r3 + 0x90)
    r = 'unit=%08x path=%08x v90=%08x top=[%s]' % (unit, path, v90, _heap(g, _u32(g, 0x804CB5A8)))
    if _ok(path): r += ' hdr(path-0x20)=' + g.mem(path - 0x20, 0x40).hex()
    return r
def _pop(g, r3):      # fn_800787E4: pops the top heap lbl_804CB5A8
    return 'pop [%s]' % _heap(g, _u32(g, 0x804CB5A8))
def _push(g, r3):     # fn_800785FC(name, size): new heap = top + top->size (or arena lbl_804CB5A0)
    t = _u32(g, 0x804CB5A8)
    return 'push top=[%s] new=%08x' % (_heap(g, t), (t + _u32(g, t + 0x1C)) if _ok(t) else _u32(g, 0x804CB5A0))
# extra per-hit text for trace, {pc: f(g, r3)}
XTRA = {0x800FFC58: _mv_end, 0x800787E4: _pop, 0x800785FC: _push}

# the game's random functions (rD fn_80089AA8.cpp); `trace OUT` + RNG gives the call list that
# the port prints with FE10_TRACE_RNG=1 (compare with tools/port/oracle/rngcmp.py)
RNG = [0x80089C1C, 0x80089C88, 0x80089CF4, 0x80089D68, 0x80089DE8]

def trace(g, addrs, out):
    """trace OUT ADDR...|RNG: breakpoints on ADDR, log 'pc lr r3 r4 r5 [mem=..] #hit time' per hit to OUT
    until an 'untrace' line. Needs Dolphin started with -d (debug mode), otherwise the JIT does
    not check breakpoints and nothing is logged. Each hit stops the CPU: slow with hot functions."""
    import select
    cf = sys.argv[2]
    base = len(open(cf).read().splitlines())
    g.drain()
    for a in addrs:
        print('Z0', hex(a), g.cmd('Z0,%x,4' % a), flush=True)
    f = open(out, 'a')
    hits = 0
    g.cmd('c', reply=False)
    while True:
        r, _, _ = select.select([g.s], [], [], 0.3)
        if r or b'$' in g.buf:
            pkt = g._recv()
            if not pkt.startswith(b'T') and not pkt.startswith(b'S'):
                continue
            regs = dict(kv.split(b':') for kv in pkt[3:].split(b';') if b':' in kv)
            pc = int(regs.get(b'40', b'0'), 16)
            lr = int(g.cmd('p43'), 16)
            r3 = int(g.cmd('p3'), 16)
            r4 = int(g.cmd('p4'), 16)
            r5 = int(g.cmd('p5'), 16)
            extra = ''
            if 0x80000000 <= r3 < 0x94000000 and pc in MEMAT:
                o, n = MEMAT[pc]
                extra = ' mem=' + g.mem(r3 + o, n).hex()
            if pc in XTRA:
                try: extra += ' ' + XTRA[pc](g, r3)
                except Exception as e: extra += ' xtra-failed:%r' % e
            hits += 1
            f.write('%08x %08x %d %d %d%s #%d %.2f\n' % (pc, lr, r3 if r3 < 0x80000000 else r3 - 0x100000000, r4, r5, extra, hits, time.time())); f.flush()
            # step over the breakpoint: remove, single-step, re-insert
            g.cmd('z0,%x,4' % pc)
            g.s.sendall(b'$s#73'); g._recv()
            g.cmd('Z0,%x,4' % pc)
            g.cmd('c', reply=False)
            continue
        lines = open(cf).read().splitlines()
        if any(l.strip() == 'untrace' for l in lines[base:]):
            g.s.sendall(b'\x03'); g._recv()
            for a in addrs:
                g.cmd('z0,%x,4' % a)
            print('trace ended,', hits, 'hits', flush=True)
            return

def watch(g, out, addrs):
    """watch OUT ADDR...: write watchpoints (Z2, 1 byte; Dolphin -d), per hit 'pc lr r3 val' to OUT, until 'untrace'"""
    import select
    cf = sys.argv[2]
    base = len(open(cf).read().splitlines())
    g.drain()
    for a in addrs:
        print('Z2', hex(a), g.cmd('Z2,%x,1' % a), flush=True)
    f = open(out, 'a'); hits = 0
    g.cmd('c', reply=False)
    while True:
        r, _, _ = select.select([g.s], [], [], 0.3)
        if r or b'$' in g.buf:
            pkt = g._recv()
            if not pkt.startswith(b'T') and not pkt.startswith(b'S'):
                continue
            regs = dict(kv.split(b':') for kv in pkt[3:].split(b';') if b':' in kv)
            pc = int(regs.get(b'40', b'0'), 16)
            lr = int(g.cmd('p43'), 16)
            vals = ' '.join(g.mem(a, 1).hex() for a in addrs)
            f.write('%08x %08x %s %s\n' % (pc, lr, pkt[:40].decode(errors='replace'), vals)); f.flush()
            hits += 1
            g.cmd('c', reply=False)
            continue
        lines = open(cf).read().splitlines()
        if any(l.strip() == 'untrace' for l in lines[base:]):
            g.s.sendall(b'\x03'); g._recv()
            for a in addrs:
                g.cmd('z2,%x,1' % a)
            print('watch ended,', hits, 'hits', flush=True)
            return

def bhook(g, outdir, addr):
    """bhook DIR ADDR: at each entry of ADDR and at its return (LR at entry) dump
    0x803C8E80+0x1648, 0x803C8DA0+0xD0 and the RNG 0x804CB5D0 to DIR/NNN_{in,out}.bin; until 'untrace'"""
    import select
    os.makedirs(outdir, exist_ok=True)
    cf = sys.argv[2]
    base = len(open(cf).read().splitlines())
    g.drain()
    print('Z0', hex(addr), g.cmd('Z0,%x,4' % addr), flush=True)
    n = 0; ret = None; idx = 0
    def snap(tag):
        def rd(a, n):
            o = b''
            while len(o) < n:
                k = min(0x400, n - len(o)); o += g.mem(a + len(o), k)
            return o
        b = rd(0x803C8E80, 0x1648); r = rd(0x803C8DA0, 0xD0); q = rd(0x804CB5D0, 6)
        open(os.path.join(outdir, '%03d_%s.bin' % (idx, tag)), 'wb').write(b + r + q)
    g.cmd('c', reply=False)
    while True:
        r, _, _ = select.select([g.s], [], [], 0.3)
        if r or b'$' in g.buf:
            pkt = g._recv()
            if not pkt.startswith(b'T') and not pkt.startswith(b'S'):
                continue
            regs = dict(kv.split(b':') for kv in pkt[3:].split(b';') if b':' in kv)
            pc = int(regs.get(b'40', b'0'), 16)
            if pc == addr:
                idx = n; n += 1
                snap('in')
                ret = int(g.cmd('p43'), 16)
                r3 = int(g.cmd('p3'), 16); r4 = int(g.cmd('p4'), 16); r5 = int(g.cmd('p5'), 16)
                open(os.path.join(outdir, '%03d_regs.txt' % idx), 'w').write('r3 %08x r4 %08x r5 %08x lr %08x\n' % (r3, r4, r5, ret))
                g.cmd('z0,%x,4' % addr)
                g.s.sendall(b'$s#73'); g._recv()
                g.cmd('Z0,%x,4' % addr)
                g.cmd('Z0,%x,4' % ret)
            elif ret is not None and pc == ret:
                snap('out')
                g.cmd('z0,%x,4' % ret); ret = None
            print('bhook hit', hex(pc), n, flush=True)
            g.cmd('c', reply=False)
            continue
        lines = open(cf).read().splitlines()
        if any(l.strip() == 'untrace' for l in lines[base:]):
            g.s.sendall(b'\x03'); g._recv()
            g.cmd('z0,%x,4' % addr)
            if ret: g.cmd('z0,%x,4' % ret)
            print('bhook ended,', n, 'calls', flush=True)
            return

try:
    main()
finally:
    import traceback; traceback.print_exc()
    print('exiting (Dolphin stub closes on disconnect)', flush=True)
    while os.path.exists(sys.argv[2] + '.hold'):
        time.sleep(1)
