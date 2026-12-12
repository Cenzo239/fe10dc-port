#!/usr/bin/env python3
"""Run an AddressSanitizer build of fe10_host on Windows: asan_run.py EXE [ARGS...]

ASan takes the lowest free hole for its shadow memory, which is 0x80000000: the game window
(docs/port/WINDOWS.md, "AddressSanitizer"). This starts the program suspended, reserves
0x80000000..0xF0000000 in it so that the shadow goes above, then lets it run; fe10_host_init
releases the reservation before it maps the window. Returns the program's exit code.
"""
import ctypes as C
import ctypes.wintypes as W
import subprocess
import sys

k = C.WinDLL("kernel32", use_last_error=True)


class SI(C.Structure):
    _fields_ = [("cb", W.DWORD), ("r", W.LPWSTR), ("desk", W.LPWSTR), ("title", W.LPWSTR)] + \
        [(n, W.DWORD) for n in ("x", "y", "xs", "ys", "xc", "yc", "fill", "flags")] + \
        [("show", W.WORD), ("cb2", W.WORD), ("r2", C.c_void_p), ("i", W.HANDLE), ("o", W.HANDLE), ("e", W.HANDLE)]


class PI(C.Structure):
    _fields_ = [("p", W.HANDLE), ("t", W.HANDLE), ("pid", W.DWORD), ("tid", W.DWORD)]


k.VirtualAllocEx.restype = C.c_void_p
k.VirtualAllocEx.argtypes = [W.HANDLE, C.c_void_p, C.c_size_t, W.DWORD, W.DWORD]
k.GetStdHandle.restype = W.HANDLE
k.SetHandleInformation.argtypes = [W.HANDLE, W.DWORD, W.DWORD]

si, pi = SI(), PI()
si.cb, si.flags = C.sizeof(si), 0x100   # STARTF_USESTDHANDLES
si.i, si.o, si.e = (k.GetStdHandle(W.DWORD(n)) for n in (-10 & 0xFFFFFFFF, -11 & 0xFFFFFFFF, -12 & 0xFFFFFFFF))
for h in (si.i, si.o, si.e):
    k.SetHandleInformation(h, 1, 1)
cmd = C.create_unicode_buffer(subprocess.list2cmdline(sys.argv[1:]))
if not k.CreateProcessW(None, cmd, None, None, True, 4, None, None, C.byref(si), C.byref(pi)):   # CREATE_SUSPENDED
    sys.exit(f"asan_run: CreateProcess failed ({C.get_last_error()})")
if k.VirtualAllocEx(pi.p, 0x80000000, 0x70000000, 0x2000, 1) != 0x80000000:   # MEM_RESERVE, PAGE_NOACCESS
    k.TerminateProcess(pi.p, 1)
    sys.exit(f"asan_run: cannot reserve the game window ({C.get_last_error()})")
k.ResumeThread(pi.t)
try:
    k.WaitForSingleObject(pi.p, 0xFFFFFFFF)
except KeyboardInterrupt:
    k.TerminateProcess(pi.p, 1)
code = W.DWORD()
k.GetExitCodeProcess(pi.p, C.byref(code))
print(f"asan_run: exit code {code.value:#x}", file=sys.stderr)
sys.exit(code.value & 0xFF)
