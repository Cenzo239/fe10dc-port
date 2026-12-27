/* Game state dump for the runtime state oracle (tools/port/oracle, docs/port/ORACLE.md).

   fe10_statedump(path, label) writes the committed parts of the game window (MEM1, the widened
   statics, MEM2) as an FE10DUMP file. Window offsets are Wii addresses (P3 identity model), so
   the oracle reads the port's memory with the same field offsets as a Dolphin RAM dump. The
   only differences it has to know about: runtime fields are little-endian here, heap
   addresses differ, and the static objects the oracle starts from (unit table, game state,
   convoy) may live in the widened region. Their window addresses go into the header ("roots").

   File (all header integers little-endian):
     "FE10DUMP"  u32 version (1)  u32 meta_len  meta (JSON, meta_len bytes)
     then chunks until EOF: u32 addr, u32 len, len bytes (pages that are all zero are left out)

   Callers: the bot command `statedump PATH [LABEL]` (bot.cpp), FE10_STATEDUMP_AT=FRAME:PATH. */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "fe10/endian.h"
#include "fe10/host.h"

extern "C" {
extern uint8_t lbl_803CAB38[];   /* game state (BMST) */
extern uint8_t* lbl_804CB810;    /* unit table, 254 x 0x3F0 */
extern uint8_t* lbl_804CB814;    /* army (force) list, 0xC each */
extern uint8_t lbl_803E92A0[];   /* convoy item pool, 300 x 0x28 */
extern uint8_t lbl_803E9000[];   /* items waiting for the convoy */
extern uint8_t lbl_803E9288[];   /* FGPT, 6 x s16 */
extern uint8_t lbl_803CA870[];   /* MIND block */
extern uint8_t lbl_804CB830[];   /* map phase byte (MDST) */
extern uint8_t lbl_804CB5D0[];   /* game RNG state, 3 x u16 (rD fn_80089AA8.cpp) */
}

namespace {
void put32(FILE* f, uint32_t v) {
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    fwrite(b, 1, 4, f);
}

/* one region, page by page; runs of non-zero pages become one chunk */
void region(FILE* f, uint32_t lo, uint32_t hi, uint64_t& bytes) {
    const uint32_t P = 0x1000;
    static const uint8_t zero[0x1000] = {0};
    uint32_t a = lo;
    while (a < hi) {
        while (a < hi && !memcmp(FE10_WII(a), zero, P)) a += P;
        if (a >= hi) break;
        uint32_t b = a;
        while (b < hi && memcmp(FE10_WII(b), zero, P)) b += P;
        put32(f, a);
        put32(f, b - a);
        fwrite(FE10_WII(a), 1, b - a, f);
        bytes += b - a;
        a = b;
    }
}

uint32_t w(const void* p) { return p ? fe10_c32(p) : 0; }
}  // namespace

extern "C" int fe10_statedump(const char* path, const char* label, int frame) {
    FILE* f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "fe10-statedump: cannot write %s\n", path);
        return -1;
    }
    char meta[1024];
    snprintf(meta, sizeof meta,
             "{\"source\":\"port\",\"endian\":\"little\",\"frame\":%d,\"label\":\"%s\",\"roots\":{"
             "\"gamestate\":%u,\"unit_table\":%u,\"forces\":%u,\"convoy\":%u,\"convoy_wait\":%u,"
             "\"fgpt\":%u,\"mind\":%u,\"map_phase\":%u,\"rng\":%u}}",
             frame, label ? label : "", w(lbl_803CAB38), w(lbl_804CB810), w(lbl_804CB814),
             w(lbl_803E92A0), w(lbl_803E9000), w(lbl_803E9288), w(lbl_803CA870), w(lbl_804CB830), w(lbl_804CB5D0));
    fwrite("FE10DUMP", 1, 8, f);
    put32(f, 1);
    put32(f, (uint32_t)strlen(meta));
    fwrite(meta, 1, strlen(meta), f);
    uint64_t bytes = 0;
    region(f, FE10_MEM1_LO, FE10_MEM1_HI, bytes);
    region(f, FE10_WIDE_LO, FE10_WIDE_HI, bytes);
    region(f, FE10_MEM2_LO, FE10_MEM2_HI, bytes);
    fclose(f);
    fprintf(stderr, "fe10-statedump: %s (%s, frame %d, %.1f MB)\n", path, label ? label : "", frame,
            bytes / 1048576.0);
    return 0;
}

/* FE10_STATEDUMP_AT=FRAME:PATH[,FRAME:PATH...]: dump at fixed frames (no bot script needed) */
extern "C" void fe10_statedump_tick(int frame) {
    static const char* spec = getenv("FE10_STATEDUMP_AT");
    if (!spec || !*spec) return;
    const char* s = spec;
    while (*s) {
        char* e;
        long at = strtol(s, &e, 0);
        if (*e != ':') return;
        const char* p = e + 1;
        const char* q = strchr(p, ',');
        std::string path(p, q ? (size_t)(q - p) : strlen(p));
        if (at == frame) fe10_statedump(path.c_str(), "frame", frame);
        if (!q) break;
        s = q + 1;
    }
}

#ifdef __APPLE__
/* rwdump PATH (bot.cpp): every static the game has, for comparing a state with the one a rewind brings back.
   Chunks: name (16 bytes), u64 address, u64 length, data; window pages that are all zero are left out. */
#include <mach-o/getsect.h>
#include <mach-o/dyld.h>
extern "C" uint8_t lbl_803CB770[];
extern "C" int fe10_rwdump(const char* path) {
    FILE* f = fopen(path, "wb");
    if (!f) return 0;
    auto put = [&](const char* name, uint64_t addr, const void* p, uint64_t n) {
        char b[16] = {};
        snprintf(b, sizeof b, "%s", name);
        fwrite(b, 1, 16, f), fwrite(&addr, 8, 1, f), fwrite(&n, 8, 1, f), fwrite(p, 1, n, f);
    };
    auto pages = [&](const char* name, uint32_t lo, uint32_t hi) {
        static const uint8_t zero[0x1000] = {};
        for (uint32_t a = lo; a < hi; a += 0x1000)
            if (memcmp(FE10_WII(a), zero, 0x1000)) put(name, a, FE10_WII(a), 0x1000);
    };
    pages("static", 0x80360000u, 0x804D4000u);
    pages("wide", FE10_WIDE_LO, FE10_WIDE_HI);
    put("units", w(lbl_804CB810), lbl_804CB810, 0xFE * 0x3F0);
    if (uint32_t l = *(const uint32_t*)lbl_803CB770) put("traps", l, FE10_WII(l), (uint64_t) * (const int32_t*)(lbl_803CB770 + 4) * 8);
    for (const char* sec : {"__data", "__bss", "__common"}) {
        unsigned long n = 0;
        if (const uint8_t* p = getsectiondata((const mach_header_64*)_dyld_get_image_header(0), "__DATA", sec, &n)) put(sec, (uint64_t)(p - (const uint8_t*)_dyld_get_image_header(0)) + 0x100000000ull, p, n);
    }
    fclose(f);
    return 1;
}
#else
extern "C" int fe10_rwdump(const char*) { return 0; }   /* the sections are read the Mach-O way */
#endif
