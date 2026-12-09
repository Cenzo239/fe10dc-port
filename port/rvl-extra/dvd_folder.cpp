/* dvd_folder.cpp: host replacement for the game's file manager entry points that the
 * M1 code reaches through tail calls (rI region 0x802383F4..0x8023FBF4):
 *
 *   fn_8023BF78(name, flags)  load a file and return its data   (fn_8023F1A4 -> here)
 *   fn_8023DE84()             out of memory: fatal             (fn_8023F19C -> here)
 *   fn_8023E264(heap, n)      purge cached files of a heap      (fn_8023FC18 -> here)
 *   fn_8023FBEC(heap)         heap created: file manager hook   (fn_800785FC)
 *
 * The real fn_8023BF78 queues a DVD/ARC/NAND read on the file thread, allocates the
 * buffer from its own expanded heap and, for LZ files, decompresses with the game's
 * fn_8017F658 (size) / fn_8017F4C8 (LZ77 type 0x10). The host reads synchronously from
 * the extracted disc folder and then calls the SAME two game functions (compiled from
 * src/game/rF_8017F400) to decompress. No file entry (FE) is registered, so the game's
 * own lookup fn_8023DCC0 (compiled natively) finds nothing and fn_8023F7EC is a no-op.
 *
 * P3: only the M1 build (fe10data_dump, -DFE10_M1_LOADER) replaces these game functions;
 * fe10_host runs the game's own file manager over the SDK-level DVD layer (dvd_rvl.cpp).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fe10/host.h"

static char sRoot[1024] = ".";

extern "C" {
int fn_8017F658(uint8_t* src);              /* game: LZ header -> size, 0 if not LZ */
int fn_8017F4C8(uint8_t* src, uint8_t* dst); /* game: LZ77 decompress */

void fe10_set_files_root(const char* dir) {
    snprintf(sRoot, sizeof sRoot, "%s", dir);
}

/* P4 audio (snd_nw4r.cpp): the sound engine maps the archive and streams itself */
const char* fe10_files_root(void) {
    return sRoot;
}

#ifdef FE10_M1_LOADER
void* fn_8023BF78(const char* name, uint32_t flags) {
    (void)flags;
    char path[2048];
    if (*name == '/' || *name == '\\') name++;
    snprintf(path, sizeof path, "%s/%s", sRoot, name);
    FILE* f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "fe10: cannot open %s\n", path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t* raw = (uint8_t*)fe10_alloc((size_t)n + 0x20, 0x20);
    if (fread(raw, 1, (size_t)n, f) != (size_t)n) {
        fprintf(stderr, "fe10: short read %s\n", path);
        exit(2);
    }
    fclose(f);
    size_t len = strlen(name);
    int lz = len > 4 && (!strcmp(name + len - 4, ".cms") || !strcmp(name + len - 4, ".cmp"));
    int size = lz ? fn_8017F658(raw) : 0;
    if (size > 0) {
        uint8_t* out = (uint8_t*)fe10_alloc((size_t)size + 0x20, 0x20);
        int got = fn_8017F4C8(raw, out);
        if (got != size) {
            fprintf(stderr, "fe10: LZ size mismatch in %s (%d != %d)\n", path, got, size);
            exit(2);
        }
        return out;
    }
    return raw;
}

void fn_8023DE84(void) {
    fprintf(stderr, "fe10: out of memory (fn_8023DE84)\n");
    abort();
}

void fn_8023E264(int heap, int n) { (void)heap; (void)n; }
void fn_8023FBEC(int heap) { (void)heap; }
#endif
}
