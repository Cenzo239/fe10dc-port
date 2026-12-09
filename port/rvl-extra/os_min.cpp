/* os_min.cpp: the minimum of OS / MEM / runtime the M1 game code calls, for the host.
 *
 * - The 4 GB game window (fe10_win) that makes 32-bit pointer slots work, and the
 *   OS arena inside it (OSGetArenaLo/Hi).
 * - Library functions the game calls by address name (fn_8xxxxxxx >= 0x8028BC54,
 *   names from lib/map.json): mutex stubs, MEM unit heap, MEM list walk, expanded-heap
 *   allocation, __construct_new_array, strcmp/strncpy.
 * - Host objects for game globals that are C++ objects with a vtable (lock objects):
 *   their vptr must be a host vtable, so they are defined here instead of generated.
 *
 * Each implementation is the documented SDK behaviour reduced to what M1 needs, not a
 * port of the SDK source (see docs/port/M1_NOTES.md).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <signal.h>
#include <sys/ucontext.h>
#include <execinfo.h>
#include <unistd.h>
#include <new>
#include <mutex>
#include <unordered_map>
#include <mach/mach.h>
#include <TargetConditionals.h>
#if TARGET_OS_IPHONE
/* iOS SDK: no mach_vm.h; vm_remap is the same call with 64-bit vm_address_t on arm64 */
#define FE10_VM_ADDR vm_address_t
#define mach_vm_remap vm_remap
#else
#include <mach/mach_vm.h>
#define FE10_VM_ADDR mach_vm_address_t
#endif
#include <mach-o/dyld.h>
#include <mach-o/getsect.h>

#include "fe10/host.h"

/* ASan does not know the window (it is mmap'ed). In sanitizer builds the host part of
   the window (file buffers, SDK heaps) starts poisoned and each fe10_alloc block is
   unpoisoned with a poisoned red zone after it. The game's own heap (OS arena) is not
   poisoned: its block allocator legitimately writes its free space. */
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#include <sanitizer/asan_interface.h>
#define FE10_POISON(p, n) ASAN_POISON_MEMORY_REGION(p, n)
#define FE10_UNPOISON(p, n) ASAN_UNPOISON_MEMORY_REGION(p, n)
#define FE10_REDZONE 64
#endif
#endif
#ifndef FE10_POISON
#define FE10_POISON(p, n) ((void)0)
#define FE10_UNPOISON(p, n) ((void)0)
#define FE10_REDZONE 0
#endif

extern "C" {

uintptr_t fe10_win;
uint32_t fe10_gqr[8];       /* Gekko GQR0-7 (fe10/gekko.h) */
static uint8_t* sBump;      /* host allocator for SDK heaps (exp heap) */
static uint8_t* sBumpEnd;

void fe10_p32_fail(const void* p) {
    fprintf(stderr, "fe10: pointer %p is outside the 32-bit game window [%#lx, +4G)\n", p,
            (unsigned long)fe10_win);
    void* bt[64];
    int n = backtrace(bt, 64);
    backtrace_symbols_fd(bt, n, 2);
    abort();
}

/* Abort-on-call stubs (generated) land here. Default: report with a backtrace and abort.
   FE10_STUB_CONTINUE=1: log each stub once and return 0 (to see how far a run gets). */
void fe10_stub_called(const char* name) {
    static const char* seen[4096];
    static int nseen;
    if (getenv("FE10_STUB_CONTINUE")) {
        for (int i = 0; i < nseen; i++)
            if (seen[i] == name) return;
        if (nseen < 4096) seen[nseen++] = name;
        fprintf(stderr, "fe10: stub %s called (continuing)\n", name);
        return;
    }
    fprintf(stderr, "fe10: unimplemented function %s called\n", name);
    void* bt[64];
    int n = backtrace(bt, 64);
    backtrace_symbols_fd(bt, n, 2);
    abort();
}

/* Stubs of SDK groups that are not needed to boot (generated as "inert", gen_data.py
   INERT_RE): log once and return 0. FE10_STUB_STRICT=1: abort like the other stubs. */
void fe10_stub_inert(const char* name) {
    static const char* seen[4096];
    static int nseen;
    if (getenv("FE10_STUB_STRICT")) {
        unsetenv("FE10_STUB_CONTINUE");
        fe10_stub_called(name);
        return;
    }
    for (int i = 0; i < nseen; i++)
        if (seen[i] == name) return;
    if (nseen < 4096) seen[nseen++] = name;
    fprintf(stderr, "fe10: inert stub %s (returns 0)\n", name);
}

/* P4: literal hardware-register accesses of game code (0xCC00xxxx: the GX write-gather pipe at
   0xCC008000 and the CP/PE/VI/PI registers) hit the host's __PAGEZERO. The fault handler
   decodes the arm64 load/store, emulates it and resumes after the instruction:
   stores to the pipe go to fe10_wgpipe_write (the GX layer: Aurora's FIFO, or dropped),
   other register stores are ignored, loads return 0. */
extern "C" __attribute__((weak)) void fe10_wgpipe_write(unsigned size, unsigned long long v) { (void)size; (void)v; }
#if defined(__aarch64__) && defined(__APPLE__)
/* FE10_TRACE_WGPIPE=1: count the pipe stores that take this fault path per code site and print
   the sites at exit (candidates for fe10/wgpipe.h, which skips the fault) */
static uintptr_t sPipePc[1024];
static unsigned long long sPipeN[1024];
static void countPipe(uintptr_t pc) {
    unsigned h = (unsigned)(pc >> 2) * 2654435761u >> 22;
    for (unsigned i = 0; i < 1024; i++, h = (h + 1) & 1023) {
        uintptr_t e = __atomic_load_n(&sPipePc[h], __ATOMIC_RELAXED);
        if (!e && __atomic_compare_exchange_n(&sPipePc[h], &e, pc, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) e = pc;
        if (e == pc) { __atomic_fetch_add(&sPipeN[h], 1, __ATOMIC_RELAXED); return; }
    }
}
extern "C" void fe10_wgpipe_report(void) {
    {
        if (!getenv("FE10_TRACE_WGPIPE")) return;
        struct { const char* fn; unsigned long long n; } f[1024];
        int nf = 0;
        unsigned long long tot = 0;
        for (int i = 0; i < 1024; i++) {
            if (!sPipePc[i]) continue;
            Dl_info di;
            const char* fn = dladdr((void*)sPipePc[i], &di) && di.dli_sname ? di.dli_sname : "?";
            int j = 0;
            while (j < nf && strcmp(f[j].fn, fn)) j++;
            if (j == nf) { f[nf].fn = fn; f[nf].n = 0; nf++; }
            f[j].n += sPipeN[i];
            tot += sPipeN[i];
        }
        fprintf(stderr, "fe10: wgpipe fault stores: %llu total\n", tot);
        for (int k = 0; k < nf; k++)
            for (int j = k + 1; j < nf; j++)
                if (f[j].n > f[k].n) { auto t = f[k]; f[k] = f[j]; f[j] = t; }
        for (int k = 0; k < nf; k++) fprintf(stderr, "fe10: wgpipe %12llu %s\n", f[k].n, f[k].fn);
    }
}
static bool emulateHw(siginfo_t* si, void* ucv) {
    uintptr_t a = (uintptr_t)(si ? si->si_addr : 0);
    /* an instruction fetch fault (a call through a bad code pointer): nothing to emulate, and
       reading the instruction at pc would fault again inside the handler */
    if (ucv && a == (uintptr_t)((ucontext_t*)ucv)->uc_mcontext->__ss.__pc) return false;
    /* P4: a sign-extended Wii address (an s32 that held a pointer, converted to a pointer by C)
       is the same access; FE10_TRACE_RAWPTR=1 logs each code site once (to fix the draft) */
    if ((a >> 32) == 0xFFFFFFFFu && (uint32_t)a >= 0x80000000u) {
        if (getenv("FE10_TRACE_RAWPTR")) {
            static uintptr_t seen[256];
            static int nseen;
            uintptr_t pc = ucv ? (uintptr_t)((ucontext_t*)ucv)->uc_mcontext->__ss.__pc : 0;
            bool found = false;
            for (int i = 0; i < nseen; i++) found |= seen[i] == pc;
            if (!found && nseen < 256) {
                seen[nseen++] = pc;
                Dl_info di;
                if (dladdr((void*)pc, &di) && di.dli_sname)
                    fprintf(stderr, "fe10: sign-extended Wii address %#lx used at %s+%#lx\n", (unsigned long)a,
                            di.dli_sname, (unsigned long)(pc - (uintptr_t)di.dli_saddr));
            }
        }
        a = (uint32_t)a;
    }
    /* P4: literal Wii RAM addresses (OS globals at 0x800000xx, uncached mirrors) used without
       the window base: the access goes to the window */
    bool ram = (a >= 0x80000000u && a < 0x81800000u) || (a >= 0x90000000u && a < 0x94000000u) ||
               (a >= 0xC0000000u && a < 0xC1800000u);
    /* the wide area (host vtable images, widened data: gen_data WIDE_BASE..WIDE_END) without the
       window base: typically a clang `virtual` call on an object with a 32-bit MWCC vptr (the vptr
       word read as an 8-byte pointer, upper half 0). Emulated as the window access, reported once
       per code site so the class can be converted (tools/port/vconv.py --force) */
    if (a >= 0x84000000u && a < 0x88000000u) {
        ram = true;
        if (ucv) {
            static uintptr_t seenw[64];
            static int nseenw;
            uintptr_t pc = (uintptr_t)((ucontext_t*)ucv)->uc_mcontext->__ss.__pc;
            bool found = false;
            for (int i = 0; i < nseenw; i++) found |= seenw[i] == pc;
            if (!found && nseenw < 64) {
                seenw[nseenw++] = pc;
                Dl_info di;
                uintptr_t lr = (uintptr_t)((ucontext_t*)ucv)->uc_mcontext->__ss.__lr;
                Dl_info dl;
                fprintf(stderr, "fe10: raw wide-area access %#lx at %s+%#lx (caller %s): clang vcall on an MWCC object?\n",
                        (unsigned long)a, dladdr((void*)pc, &di) && di.dli_sname ? di.dli_sname : "?",
                        (unsigned long)(pc - (uintptr_t)di.dli_saddr), dladdr((void*)lr, &dl) && dl.dli_sname ? dl.dli_sname : "?");
            }
        }
    }
    /* P4: a NULL pointer plus a small offset (the game reads through a null record pointer, e.g.
       fn_800F416C reading job +0x18 -> 0 +0x24 for non-laguz classes). On the Wii such a read
       does not fault (Dolphin returns 0); here it reads the zero-filled window page at that
       offset (a zero page) and writes are discarded. Reported once per code site. */
    /* from 0x4: the game also reads NULL+4/+8 (Hammerne: the item "unit" has no army, AuraOn reads
       team+8 -> address 8, which reads 0 on the Wii/Dolphin); a plain NULL+0 read still crashes */
    bool low = (a >= 0x4 && a < 0x10000u) || (a - fe10_win >= 0x4 && a - fe10_win < 0x10000u);
    if (low && a >= fe10_win) a -= fe10_win;
    if (low && ucv) {
        static uintptr_t seen[64];
        static int nseen;
        uintptr_t pc = (uintptr_t)((ucontext_t*)ucv)->uc_mcontext->__ss.__pc;
        bool found = false;
        for (int i = 0; i < nseen; i++) found |= seen[i] == pc;
        if (!found && nseen < 64) {
            seen[nseen++] = pc;
            Dl_info di;
            if (dladdr((void*)pc, &di) && di.dli_sname)
                fprintf(stderr, "fe10: null-page access %#lx at %s+%#lx (emulated as a read of 0)\n", (unsigned long)a,
                        di.dli_sname, (unsigned long)(pc - (uintptr_t)di.dli_saddr));
            static int bt = -1;   /* FE10_NULLPAGE_BT=1: also the callers (frame-pointer chain) */
            if (bt < 0) bt = getenv("FE10_NULLPAGE_BT") != nullptr;
            if (bt) {
                uintptr_t fp = (uintptr_t)((ucontext_t*)ucv)->uc_mcontext->__ss.__fp;
                uintptr_t lr = (uintptr_t)((ucontext_t*)ucv)->uc_mcontext->__ss.__lr;
                for (int k = 0; k < 8 && lr; k++) {
                    Dl_info dj;
                    if (dladdr((void*)lr, &dj) && dj.dli_sname)
                        fprintf(stderr, "fe10:   caller %s+%#lx\n", dj.dli_sname, (unsigned long)(lr - (uintptr_t)dj.dli_saddr));
                    if (!fp || fp & 7) break;
                    lr = ((uintptr_t*)fp)[1];
                    fp = ((uintptr_t*)fp)[0];
                }
            }
        }
        ram = true;
    }
    if (!ucv || (!ram && (a < 0xCC000000u || a >= 0xCD000000u))) return false;
    ucontext_t* uc = (ucontext_t*)ucv;
    __darwin_arm_thread_state64& ts = uc->uc_mcontext->__ss;
    uint32_t in = *(const uint32_t*)(uintptr_t)ts.__pc;
    unsigned size = in >> 30, V = (in >> 26) & 1, opc = (in >> 22) & 3, Rn = (in >> 5) & 31, Rt = in & 31;
    bool wb = false;
    long long off = 0;
    if ((in & 0x3B000000u) == 0x39000000u) {            /* unsigned immediate */
    } else if ((in & 0x3B200000u) == 0x38000000u) {     /* unscaled / pre / post index */
        unsigned m = (in >> 10) & 3;
        if (m == 1 || m == 3) { wb = true; off = (long long)((int32_t)(in << 11) >> 23); }
    } else if ((in & 0x3B200C00u) == 0x38200800u) {     /* register offset */
    } else {
        return false;
    }
    bool load;
    unsigned bytes;
    if (V) {
        load = opc & 1;
        bytes = (opc & 2) ? 16 : 1u << size;
    } else {
        load = opc != 0;
        bytes = 1u << size;
    }
    if (ram) {
        static uint8_t sNullPage[0x10010];   /* reads of NULL + offset see zeros (writes are discarded on the next read) */
        uint8_t* m = low ? (memset(sNullPage, 0, sizeof sNullPage), sNullPage + a)
                         : (uint8_t*)(fe10_win + (a >= 0xC0000000u ? a - 0x40000000u : a));
        if (load) {
            if (V) {
                memset(&uc->uc_mcontext->__ns.__v[Rt], 0, sizeof(uc->uc_mcontext->__ns.__v[Rt]));
                memcpy(&uc->uc_mcontext->__ns.__v[Rt], m, bytes);
            } else if (Rt != 31) {
                uint64_t v = 0;
                memcpy(&v, m, bytes);
                if (opc >= 2 && bytes < 8) {          /* LDRS*: sign-extend (to 64, or 32 for opc 3) */
                    int sh = 64 - 8 * (int)bytes;
                    v = (uint64_t)((int64_t)(v << sh) >> sh);
                    if (opc == 3) v &= 0xFFFFFFFFull;
                }
                ts.__x[Rt] = v;
            }
        } else {
            uint64_t v = 0;
            if (V) memcpy(&v, &uc->uc_mcontext->__ns.__v[Rt], bytes > 8 ? 8 : bytes);
            else if (Rt != 31) v = ts.__x[Rt];
            memcpy(m, &v, bytes > 8 ? 8 : bytes);
        }
    } else if (load) {
        if (V) memset(&uc->uc_mcontext->__ns.__v[Rt], 0, sizeof(uc->uc_mcontext->__ns.__v[Rt]));
        else if (Rt != 31) ts.__x[Rt] = 0;
    } else if (a >= 0xCC008000u && a < 0xCC008008u) {
        unsigned long long v = 0;
        if (V) memcpy(&v, &uc->uc_mcontext->__ns.__v[Rt], bytes > 8 ? 8 : bytes);
        else if (Rt != 31) v = ts.__x[Rt];
        if (bytes == 16) bytes = 8;
        static const bool trace = getenv("FE10_TRACE_WGPIPE");
        if (trace) countPipe((uintptr_t)ts.__pc);
        fe10_wgpipe_write(bytes, v);
    }
    if (wb && Rn != 31) ts.__x[Rn] += off;
    ts.__pc += 4;
    return true;
}
#endif

extern "C" { const void* fe10_last_proc; uint32_t fe10_last_fn; }
extern "C" {   /* crashreport.cpp */
void fe10_crash_init(void);
int fe10_crash_try_continue(int sig, siginfo_t* si, void* uc);
void fe10_crash_fatal(int sig, siginfo_t* si, void* uc);
}
static void crash(int sig, siginfo_t* si, void* uc) {
    static unsigned long nSig;
    ++nSig;
    {   /* per-pc histogram of faults, printed now and then (async-signal-safe) */
        static uintptr_t hp[64]; static unsigned hc[64];
        uintptr_t pc_ = uc ? (uintptr_t)((ucontext_t*)uc)->uc_mcontext->__ss.__pc : 0;
        for (int i = 0; i < 64; i++) { if (hp[i] == pc_ || hp[i] == 0) { hp[i] = pc_; hc[i]++; break; } }
        if (nSig == 3000 || nSig == 30000) {
            for (int i = 0; i < 64 && hp[i]; i++) {
                if (hc[i] < 50) continue;
                Dl_info di{};
                char b[160];
                int k = snprintf(b, sizeof b, "fe10: fault pc %s+%#lx x%u\n", dladdr((void*)hp[i], &di) && di.dli_sname ? di.dli_sname : "?",
                                 (unsigned long)(hp[i] - (uintptr_t)di.dli_saddr), hc[i]);
                write(2, b, k);
            }
        }
    }
    if (nSig == 200000) {
        Dl_info di{};
        uintptr_t pc = uc ? (uintptr_t)((ucontext_t*)uc)->uc_mcontext->__ss.__pc : 0;
        fprintf(stderr, "fe10: %lu signals, last %d at %p pc %s+%#lx\n", nSig, sig, si ? si->si_addr : NULL,
                dladdr((void*)pc, &di) && di.dli_sname ? di.dli_sname : "?", (unsigned long)(pc - (uintptr_t)di.dli_saddr));
    }
#if defined(__aarch64__) && defined(__APPLE__)
    if ((sig == SIGSEGV || sig == SIGBUS) && emulateHw(si, uc)) {
        /* a loop that only ever touches hardware registers (a bad pointer into 0xCCxxxxxx):
           report it instead of spinning */
        static unsigned long nHw;
        if (++nHw == 100000 || nHw == 1000000) {
            fprintf(stderr, "fe10: %lu emulated hardware accesses, last at %p\n", nHw, si ? si->si_addr : NULL);
            if (fe10_last_proc)
                fprintf(stderr, "fe10: last process callback: proc %p script %#x fn %#x\n", fe10_last_proc,
                        *(const uint32_t*)fe10_last_proc, fe10_last_fn);
        }
        return;
    }
    /* crashreport.cpp: a bad data access or call in game code; in an interactive run the
       player may choose to skip it (load 0 / store dropped / call returns 0) */
    if ((sig == SIGSEGV || sig == SIGBUS) && fe10_crash_try_continue(sig, si, uc)) return;
#endif
    void* bt[64];
    int n = backtrace(bt, 64);
    fprintf(stderr, "fe10: signal %d at address %p, backtrace:\n", sig, si ? si->si_addr : NULL);
    backtrace_symbols_fd(bt, n, 2);
    if (fe10_last_proc)
        fprintf(stderr, "fe10: last process callback: proc %p script %#x fn %#x\n", fe10_last_proc,
                *(const uint32_t*)fe10_last_proc, fe10_last_fn);
#if defined(__aarch64__) && defined(__APPLE__)
    if (uc) {
        const __darwin_arm_thread_state64& ts = ((ucontext_t*)uc)->uc_mcontext->__ss;
        fprintf(stderr, "fe10: pc %#llx lr %#llx sp %#llx\n", (unsigned long long)ts.__pc,
                (unsigned long long)ts.__lr, (unsigned long long)ts.__sp);
        for (int i = 0; i < 29; i++)
            fprintf(stderr, "x%-2d %016llx%s", i, (unsigned long long)ts.__x[i], i % 4 == 3 ? "\n" : "  ");
        fprintf(stderr, "\n");
    }
#endif
    fe10_crash_fatal(sig, si, uc);   /* report folder + alert (crashreport.cpp) */
    _exit(128 + sig);
}

/* Generated tables (fe10_host: hostgen/host_data.c; weak so that M1 links without them):
   templates of the static data objects and the function handle table. */
struct fe10_win_image { unsigned addr, size; const void* src; };
struct fe10_fn_ent { unsigned wii; void* fn; };
__attribute__((weak)) extern const struct fe10_win_image fe10_win_images[] = {{0, 0, 0}};
__attribute__((weak)) extern const struct fe10_fn_ent fe10_fn_table[] = {{0, 0}};
__attribute__((weak)) extern const unsigned fe10_fn_count = 0;
static struct fe10_fn_ent* sFnByHost;   /* fe10_fn_table sorted by host address */

static void aliasData(void);
static void commit(uint32_t lo, uint32_t hi) {
    if (mprotect((void*)(fe10_win + lo), hi - lo, PROT_READ | PROT_WRITE)) { perror("mprotect"); exit(1); }
}
static void mirror(uint32_t from, uint32_t to, uint32_t size) {
    FE10_VM_ADDR target = fe10_win + to;
    vm_prot_t cur, max;
    kern_return_t kr = mach_vm_remap(mach_task_self(), &target, size, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE,
                                     mach_task_self(), fe10_win + from, FALSE, &cur, &max, VM_INHERIT_NONE);
    if (kr != KERN_SUCCESS) fprintf(stderr, "fe10: uncached mirror %#x -> %#x failed (%d)\n", from, to, kr);
}
static void wr32(uint32_t a, uint32_t v) { *(uint32_t*)(fe10_win + a) = v; }

/* The 4 GB window at FE10_WIN_BASE (docs/port/P3_BOOT.md 1): reserved with a hint (never
   MAP_FIXED, which could replace an existing mapping) and checked. Regions committed: host
   memory, MEM1 (low memory, DOL data, arena), widened statics, MEM2. */
void fe10_host_init(void) {
    const uintptr_t G4 = 0x100000000ull;
    void* r = mmap((void*)FE10_WIN_BASE, G4, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (r != (void*)FE10_WIN_BASE) {
        fprintf(stderr, "fe10: cannot reserve the game window at %#llx (got %p)\n", FE10_WIN_BASE, r);
        exit(1);
    }
    fe10_win = (uintptr_t)r;
    aliasData();
    commit(FE10_HOSTMEM_LO, FE10_HOSTMEM_HI);
    commit(FE10_MEM1_LO, FE10_MEM1_HI);
    commit(FE10_WIDE_LO, FE10_WIDE_HI);
    commit(FE10_MEM2_LO, FE10_MEM2_HI);
    /* uncached mirrors (P3 round 2): game code addresses MEM1/MEM2 also through
       0xC0000000 / 0xD0000000 (`(u32)p + 0x40000000`); same physical pages */
    mirror(0x80000000u, 0xC0000000u, FE10_MEM1_HI - 0x80000000u);
    mirror(0x90000000u, 0xD0000000u, FE10_MEM2_HI - 0x90000000u);
    sBump = (uint8_t*)FE10_WII(FE10_HOSTMEM_LO);
    sBumpEnd = (uint8_t*)FE10_WII(FE10_HOSTMEM_HI);
    FE10_POISON(sBump, (size_t)(sBumpEnd - sBump));
    /* __init_data: static data templates -> their window addresses */
    int nimg = 0;
    for (const fe10_win_image* im = fe10_win_images; im->size; im++, nimg++)
            memcpy(FE10_WII(im->addr), im->src, im->size);
    if (fe10_fn_count) {
        sFnByHost = (fe10_fn_ent*)malloc(sizeof(fe10_fn_ent) * fe10_fn_count);
        memcpy(sFnByHost, fe10_fn_table, sizeof(fe10_fn_ent) * fe10_fn_count);
        qsort(sFnByHost, fe10_fn_count, sizeof(fe10_fn_ent), [](const void* a, const void* b) {
            uintptr_t x = (uintptr_t)((const fe10_fn_ent*)a)->fn, y = (uintptr_t)((const fe10_fn_ent*)b)->fn;
            return x < y ? -1 : x > y;
        });
    }
    /* OS low memory globals (native byte order: read by host-compiled code) */
    wr32(0x80000028, 0x01800000);           /* physical MEM1 size */
    wr32(0x800000F0, 0x01800000);           /* simulated memory size */
    wr32(0x800000F8, 243000000);            /* bus clock */
    wr32(0x800000FC, 729000000);            /* CPU clock */
    wr32(0x80003118, 0x04000000);           /* MEM2 size */
    wr32(0x80003120, FE10_MEM2_ARENA_HI);
    fe10_locks_init();
    if (getenv("FE10_TRACE_INIT"))
        fprintf(stderr, "fe10: %d static data images copied, %u function handles\n", nimg,
                fe10_fn_count);
    if (!getenv("FE10_NO_CRASH_HANDLER")) {  /* sanitizer builds report on their own */
        fe10_crash_init();
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = crash;
        sa.sa_flags = SA_SIGINFO;
        static const int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT};
        for (int sg : sigs) sigaction(sg, &sa, NULL);
    }
}

/* Data alias (docs/port/P3_BOOT.md 2): the host image's __DATA_CONST and __DATA segments
   (C globals and statics of game and host objects, M1's generated data) are mapped a
   second time into the window at FE10_ALIAS_LO (same physical pages), so that a pointer to
   a host global has a 32-bit form: fe10_c32 gives the alias address, fe10_p32 of it points
   at the same memory. Raw `(u32)&global` truncation still does not work (site to fix). */
static uintptr_t sAliasLo, sAliasHi;
static void fe10_locale_init(void);
static void aliasData(void) {
    const struct mach_header_64* mh = (const struct mach_header_64*)_dyld_get_image_header(0);
    unsigned long n1 = 0, n2 = 0;
    uint8_t* c = getsegmentdata(mh, "__DATA_CONST", &n1);
    uint8_t* d = getsegmentdata(mh, "__DATA", &n2);
    uintptr_t lo = (uintptr_t)(c && n1 ? c : d), hi = (uintptr_t)d + n2;
    if (c && n1 && (uintptr_t)c + n1 > hi) hi = (uintptr_t)c + n1;
    if (d && (uintptr_t)d < lo) lo = (uintptr_t)d;
    const uintptr_t pg = 16384;
    lo &= ~(pg - 1);
    hi = (hi + pg - 1) & ~(pg - 1);
    if (hi - lo > FE10_ALIAS_HI - FE10_ALIAS_LO) {
        fprintf(stderr, "fe10: data segments too large for the alias region\n");
        return;
    }
    FE10_VM_ADDR target = fe10_win + FE10_ALIAS_LO;
    vm_prot_t cur, max;
    kern_return_t kr = mach_vm_remap(mach_task_self(), &target, hi - lo, 0, VM_FLAGS_FIXED | VM_FLAGS_OVERWRITE,
                                     mach_task_self(), lo, FALSE, &cur, &max, VM_INHERIT_NONE);
    if (kr != KERN_SUCCESS) {
        fprintf(stderr, "fe10: mach_vm_remap of the data segments failed (%d)\n", kr);
        return;
    }
    sAliasLo = lo;
    sAliasHi = hi;
    fe10_locale_init();
}
/* P4: string literals of host-compiled game code live in the executable's __TEXT,__cstring
   (outside the window); the game stores them in 32-bit slots (message ids, sound names).
   They get a copy in the window, one per literal address (read-only data, never freed). */
static uint32_t internString(const void* p) {
    static uintptr_t lo, hi;
    if (!hi) {
        unsigned long size = 0;
        const struct mach_header_64* mh = (const struct mach_header_64*)_dyld_get_image_header(0);
        uint8_t* d = getsectiondata(mh, "__TEXT", "__cstring", &size);
        lo = (uintptr_t)d;
        hi = lo + size;
    }
    uintptr_t a = (uintptr_t)p;
    if (a - lo >= hi - lo) return 0;
    static std::mutex mu;
    static std::unordered_map<uintptr_t, uint32_t> map;
    std::lock_guard<std::mutex> g(mu);
    uint32_t& w = map[a];
    if (!w) {
        size_t n = strlen((const char*)p) + 1;
        void* c = fe10_alloc(n, 4);
        memcpy(c, p, n);
        w = (uint32_t)((uintptr_t)c - fe10_win);
    }
    return w;
}

uint32_t fe10_c32_slow(const void* p) {
    uintptr_t a = (uintptr_t)p;
    /* a sign-extended Wii address (s32 that held a pointer) or a raw zero-extended one: the
       address itself (see emulateHw) */
    if (((a >> 32) == 0xFFFFFFFFu || (a >> 32) == 0) && (uint32_t)a >= 0x80000000u && (uint32_t)a < 0x94000000u)
        return (uint32_t)a;
    if (a - sAliasLo < sAliasHi - sAliasLo) return (uint32_t)(FE10_ALIAS_LO + (a - sAliasLo));
    uint32_t h = fe10_fn2wii(p);
    if (!h) h = internString(p);
    if (!h) fe10_p32_fail(p);
    return h;
}

/* handle table (docs/port/P3_BOOT.md 2) */
uint32_t fe10_fn2wii(const void* fn) {
    if (!sFnByHost) return 0;
    size_t lo = 0, hi = fe10_fn_count;
    while (lo < hi) {
        size_t m = (lo + hi) / 2;
        if ((uintptr_t)sFnByHost[m].fn < (uintptr_t)fn) lo = m + 1; else hi = m;
    }
    return lo < fe10_fn_count && sFnByHost[lo].fn == fn ? sFnByHost[lo].wii : 0;
}
void* fe10_wii2fn(uint32_t wii) {
    size_t lo = 0, hi = fe10_fn_count;
    while (lo < hi) {
        size_t m = (lo + hi) / 2;
        if (fe10_fn_table[m].wii < wii) lo = m + 1; else hi = m;
    }
    if (lo < fe10_fn_count && fe10_fn_table[lo].wii == wii) return fe10_fn_table[lo].fn;
    fprintf(stderr, "fe10: no host function for Wii code address %#x\n", wii);
    return NULL;
}

void* fe10_alloc(size_t size, size_t align) {
    if (align < 32) align = 32;
    uintptr_t p = ((uintptr_t)sBump + align - 1) & ~(uintptr_t)(align - 1);
    if (p + size > (uintptr_t)sBumpEnd) { fprintf(stderr, "fe10: window full\n"); abort(); }
    sBump = (uint8_t*)(p + size + FE10_REDZONE);
    FE10_UNPOISON((void*)p, size);
    memset((void*)p, 0, size);
    return (void*)p;
}

/* ---- OS arenas (OSArena.c behaviour; values: docs/port/P3_BOOT.md 1) ---- */
static void* sMem1Lo = FE10_WII(FE10_MEM1_ARENA_LO);
static void* sMem1Hi = FE10_WII(FE10_MEM1_ARENA_HI);
static void* sMem2Lo = FE10_WII(FE10_MEM2_ARENA_LO);
static void* sMem2Hi = FE10_WII(FE10_MEM2_ARENA_HI);
void* OSGetMEM1ArenaLo(void) { return sMem1Lo; }
void* OSGetMEM1ArenaHi(void) { return sMem1Hi; }
void* OSGetMEM2ArenaLo(void) { return sMem2Lo; }
void* OSGetMEM2ArenaHi(void) { return sMem2Hi; }
void* OSGetArenaLo(void) { return sMem1Lo; }
void* OSGetArenaHi(void) { return sMem1Hi; }
void OSSetMEM1ArenaLo(void* p) { sMem1Lo = fe10_wptr(p); }
void OSSetMEM1ArenaHi(void* p) { sMem1Hi = fe10_wptr(p); }
void OSSetMEM2ArenaLo(void* p) { sMem2Lo = fe10_wptr(p); }
void OSSetMEM2ArenaHi(void* p) { sMem2Hi = fe10_wptr(p); }
void OSSetArenaLo(void* p) { sMem1Lo = fe10_wptr(p); }
void OSSetArenaHi(void* p) { sMem1Hi = fe10_wptr(p); }
/* OSAllocFromMEM1ArenaLo / ...Hi (OSArena.c) */
static void* arenaAlloc(void** lo, uint32_t size, uint32_t align, int fromHi, void** hi) {
    if (!align) align = 4;
    if (fromHi) {
        uintptr_t h = ((uintptr_t)*hi - size) & ~(uintptr_t)(align - 1);
        *hi = (void*)h;
        return (void*)h;
    }
    uintptr_t l = ((uintptr_t)*lo + align - 1) & ~(uintptr_t)(align - 1);
    *lo = (void*)(((l + size) + align - 1) & ~(uintptr_t)(align - 1));
    return (void*)l;
}
void* OSAllocFromMEM1ArenaLo(uint32_t size, uint32_t align) { return arenaAlloc(&sMem1Lo, size, align, 0, &sMem1Hi); }
void* OSAllocFromMEM1ArenaHi(uint32_t size, uint32_t align) { return arenaAlloc(&sMem1Lo, size, align, 1, &sMem1Hi); }
void* OSAllocFromMEM2ArenaLo(uint32_t size, uint32_t align) { return arenaAlloc(&sMem2Lo, size, align, 0, &sMem2Hi); }
void* OSAllocFromMEM2ArenaHi(uint32_t size, uint32_t align) { return arenaAlloc(&sMem2Lo, size, align, 1, &sMem2Hi); }

/* strcmp, strncpy (MSL) */
int fn_80291188(const char* a, const char* b) { return strcmp(a, b); }
char* fn_802910CC(char* d, const char* s, int n) { return strncpy(d, s, (size_t)n); }

/* ---- MEMGetNextListObject (NW4R copy at 0x802BC2A4) ---- */
struct HostMEMList { void* head; void* tail; uint16_t num; uint16_t offset; };
struct HostMEMLink { void* prev; void* next; };
/* weak: fe10_host's os_mem.c has the Wii-layout list (P3 round 2); M1 keeps this one */
__attribute__((weak)) void* fn_802BC2A4(void* list, void* obj) {
    HostMEMList* l = (HostMEMList*)fe10_wptr(list);
    obj = fe10_wptr(obj);
    if (!obj) return l->head;
    return ((HostMEMLink*)((uint8_t*)obj + l->offset))->next;
}

/* ---- __construct_new_array (MWCC runtime, NMWException.cpp) ----
   block layout: [0] element size, [1] count (16-byte header), elements follow. */
void* fn_8028BE18(void* block, void* (*ctor)(void*), void* dtor, uint32_t size, uint32_t n) {
    (void)dtor;
    if (!block) return NULL;
    ((uint32_t*)block)[0] = size;
    ((uint32_t*)block)[1] = n;
    uint8_t* p = (uint8_t*)block + 0x10;
    if (ctor)
        for (uint32_t i = 0; i < n; i++) ctor(p + i * size);
    return (uint8_t*)block + 0x10;
}

/* ---- __construct_array / __destroy_arr (MWCC runtime, NMWException.cpp) and
        __register_global_object (global_destructor_chain.c) ----
   MWCC constructor/destructor pointers take (object, flag): ctor flag 1, dtor flag -1. */
typedef void* (*fe10_ctordtor)(void*, short);
void fn_8028BFD8(void* p, fe10_ctordtor ctor, fe10_ctordtor dtor, uint32_t size, uint32_t n) {
    (void)dtor;
    if (ctor)
        for (uint32_t i = 0; i < n; i++) ctor((uint8_t*)p + i * size, 1);
}
void fn_8028C0D0(void* p, fe10_ctordtor dtor, uint32_t size, uint32_t n) {
    if (dtor)
        for (uint32_t i = n; i-- > 0;) dtor((uint8_t*)p + i * size, -1);
}
/* static objects are never destroyed on the host (the Wii never runs the chain either) */
void fn_8028BDB8(void* obj, void* dtor, void* node) { (void)obj; (void)dtor; (void)node; }
/* the same three under their runtime names (some game files call them by name) */
void __construct_array(void* p, fe10_ctordtor ctor, fe10_ctordtor dtor, uint32_t size, uint32_t n) {
    fn_8028BFD8(p, ctor, dtor, size, n);
}
void __destroy_arr(void* p, fe10_ctordtor dtor, uint32_t size, uint32_t n) { fn_8028C0D0(p, dtor, size, n); }
void __register_global_object(void* obj, void* dtor, void* node) { fn_8028BDB8(obj, dtor, node); }

} /* extern "C" */

/* ---- lock objects ----
   Game code calls them through the vtable (slot 0 = lock, slot 2 = unlock, MWCC slot
   offsets 0x08/0x10). The Wii objects are constructed by static initialisers we do not
   run, so the host constructs its own object (host vptr) in the storage of the game
   symbol. */
struct HostLock {
    virtual int lock() { return 0; }
    virtual int slot1() { return 0; }
    virtual int unlock() { return 0; }
    uint8_t mutex[0x18];
};
extern "C" {
/* rO name table lock: `#define LOCK ((Lock*)lbl_803CD828)` in fn_80075AC0.cpp */
alignas(16) uint8_t lbl_803CD828[0x40];
/* rI file manager statics (fn_fe.h, host build: one shared copy, see M1_NOTES) */
alignas(16) uint8_t fe10_fe_sA[0x20];
alignas(16) uint8_t fe10_fe_sB[0x20];
alignas(16) uint8_t fe10_fe_sPad[0x20];
alignas(16) uint8_t fe10_fe_sLock[0x40];
alignas(16) uint8_t fe10_fe_sQ1[0x40];
alignas(16) uint8_t fe10_fe_sQ2[0x40];
alignas(16) uint8_t fe10_fe_sThread[0x400];
alignas(16) uint8_t fe10_fe_sStack[0x2000];

void fe10_locks_init(void) {
    static_assert(sizeof(HostLock) <= 0x40, "lock storage");
    new (lbl_803CD828) HostLock();
    new (fe10_fe_sLock) HostLock();
    /* empty MEMLists; offset of the link inside the entry is irrelevant while empty */
}
}

/* ---- MSL "C" locale (_current_locale, lbl_80393728) ----
   Game code (rI fn_802383F4.cpp up()/low()) follows lbl_80393728.c->cls / ->lower. The
   DOL object holds Wii pointers to MSL ctype tables, so the host defines a copy in the Wii
   layout (P3 round 3: the game's LocS/Loc are Wii layout, 32-bit pointer slots):
   LocS { u8 p[0x38]; u32 c; } and Loc { u8 p[8]; u32 cls; u8 pc[4]; u32 lower; }, slots =
   alias addresses of host globals, filled by fe10_locale_init() once the alias exists.
   Only the bits the game reads are filled (0x200 = upper case). */
namespace {
struct HostLoc { uint8_t p[8]; uint32_t cls; uint8_t pc[4]; uint32_t lower; };
struct HostLocS { uint8_t p[0x38]; uint32_t c; };
uint16_t sCls[256];
uint8_t sLower[256];
HostLoc sLoc;
}
extern "C" HostLocS lbl_80393728 = {{0}, 0};
static void fe10_locale_init(void) {
    for (int i = 0; i < 256; i++) {
        sLower[i] = (uint8_t)(i >= 'A' && i <= 'Z' ? i + 32 : i);
        sCls[i] = (uint16_t)(i >= 'A' && i <= 'Z' ? 0x200 : 0);
    }
    sLoc.cls = fe10_c32_slow(sCls);
    sLoc.lower = fe10_c32_slow(sLower);
    lbl_80393728.c = fe10_c32_slow(&sLoc);
}

/* Pooled data access (MWCC addresses several objects of a unit through one base, base+off
   crossing into the next object): the window objects are placed separately, so map
   base+off through the Wii addresses (fe10_data_table, tools/port/gen_data.py). */
struct fe10_data_ent { unsigned wii, win, size; };
extern "C" const fe10_data_ent fe10_data_table[];
extern "C" const unsigned fe10_data_count;
extern "C" void* fe10_pool(const void* base, unsigned off) {
    const uint32_t w = (uint32_t)((uintptr_t)base - fe10_win);
    static std::unordered_map<uint32_t, uint32_t> byWin;   /* window -> wii */
    static std::once_flag once;
    std::call_once(once, [] { for (unsigned i = 0; i < fe10_data_count; i++) byWin[fe10_data_table[i].win] = fe10_data_table[i].wii; });
    auto it = byWin.find(w);
    if (it == byWin.end()) return (char*)base + off;
    const uint32_t a = it->second + off;
    size_t lo = 0, hi = fe10_data_count;
    while (lo < hi) {   /* last entry with wii <= a */
        size_t m = (lo + hi) / 2;
        if (fe10_data_table[m].wii <= a) lo = m + 1; else hi = m;
    }
    if (lo == 0) return (char*)base + off;
    const fe10_data_ent& e = fe10_data_table[lo - 1];
    if (a >= e.wii + e.size) return (char*)base + off;
    return (void*)(fe10_win + e.win + (a - e.wii));
}
