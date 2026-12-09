/* m1_mem.cpp: M1-only shims (fe10data_dump): OS mutexes as no-ops and minimal MEM heaps.
 *
 * fe10_host (P3) uses the real implementations instead: OS threads/mutexes in
 * port/rvl-extra/os_rvl.cpp and the decomp's MEM library sources (lib/ogws) compiled for
 * the host (docs/port/P3_BOOT.md). Kept for M1 so that tools/port/m1_check.sh compares the
 * same code path as before.
 */
#include <stdint.h>
#include <stddef.h>

#include "fe10/host.h"

extern "C" {

/* OSLockMutex / OSUnlockMutex: single-threaded host, nothing to do */
void fn_8031DD44(void* m) { (void)m; }
void fn_8031DE20(void* m) { (void)m; }

/* ---- MEM unit heap (MEMCalcHeapSizeForUnitHeap / MEMCreateUnitHeapEx /
        MEMAllocFromUnitHeap / MEMFreeToUnitHeap) ---- */
struct UnitHeap {
    void* free;
    uint32_t unit;
};
static uint32_t alignUp(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }
uint32_t fn_8030EC9C(uint32_t unit, uint32_t num, int align) {
    if (align < 4) align = 4;
    return alignUp(sizeof(UnitHeap), (uint32_t)align) + num * alignUp(unit, (uint32_t)align) + (uint32_t)align;
}
void* fn_8030EA0C(void* start, uint32_t size, uint32_t unit, int align, int opt) {
    (void)opt;
    if (align < 4) align = 4;
    uintptr_t a = ((uintptr_t)start + align - 1) & ~(uintptr_t)(align - 1);
    UnitHeap* h = (UnitHeap*)a;
    uint32_t u = alignUp(unit, (uint32_t)align);
    uintptr_t p = (a + sizeof(UnitHeap) + align - 1) & ~(uintptr_t)(align - 1);
    uintptr_t end = (uintptr_t)start + size;
    h->unit = u;
    h->free = NULL;
    void** last = &h->free;
    for (; p + u <= end; p += u) {
        *last = (void*)p;
        last = (void**)p;
    }
    *last = NULL;
    return h;
}
void* fn_8030EB98(void* heap) {
    UnitHeap* h = (UnitHeap*)heap;
    void* p = h->free;
    if (p) h->free = *(void**)p;
    return p;
}
void fn_8030EC2C(void* heap, void* p) {
    UnitHeap* h = (UnitHeap*)heap;
    *(void**)p = h->free;
    h->free = p;
}

/* ---- MEM expanded heap: MEMAllocFromExpHeapEx / MEMFreeToExpHeap (handle ignored) ---- */
void* fn_8030E344(uint32_t heap, uint32_t size, int align) {
    (void)heap;
    return fe10_alloc(size, (size_t)(align < 0 ? -align : align));
}
void fn_8030E3F4(uint32_t heap, void* p) { (void)heap; (void)p; }


} /* extern "C" */
