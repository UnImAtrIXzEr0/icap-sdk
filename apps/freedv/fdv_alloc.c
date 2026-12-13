/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Small heap for codec2 (__EMBEDDED__ build) on the arena the app gets from the loader.
 * First-fit free list with neighbour coalescing; 8-byte aligned blocks with an 8-byte header.
 * codec2's LDPC decoder allocates and frees per frame, so free must really free.
 * Also serves plain malloc/calloc/free, which parts of codec2 call directly (FDV_OWN_MALLOC). */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct blk { uint32_t size; uint32_t used; } blk;   /* size includes the header */
static uint8_t *h_base, *h_end;
static size_t h_inuse, h_peak;

void fdv_arena_init(void *base, size_t size)
{
    uintptr_t b = ((uintptr_t)base + 7u) & ~(uintptr_t)7u;
    size_t n = (size - (b - (uintptr_t)base)) & ~(size_t)7u;
    h_base = (uint8_t *)b; h_end = h_base + n; h_inuse = h_peak = 0;
    blk *f = (blk *)h_base; f->size = (uint32_t)n; f->used = 0;
}
size_t fdv_arena_used(void) { return h_peak; }

void *codec2_malloc(size_t n)
{
    if (!h_base || n > 0x7fffffffu) return 0;
    uint32_t need = (uint32_t)((n + sizeof(blk) + 7u) & ~(size_t)7u);
    for (uint8_t *p = h_base; p < h_end; p += ((blk *)p)->size) {
        blk *b = (blk *)p;
        if (b->used) continue;
        while (p + b->size < h_end && !((blk *)(p + b->size))->used)     /* lazy coalesce */
            b->size += ((blk *)(p + b->size))->size;
        if (b->size < need) continue;
        if (b->size - need >= 2 * sizeof(blk)) {                         /* split */
            blk *r = (blk *)(p + need); r->size = b->size - need; r->used = 0; b->size = need;
        }
        b->used = 1; h_inuse += b->size; if (h_inuse > h_peak) h_peak = h_inuse;
        return b + 1;
    }
    return 0;
}
void codec2_free(void *ptr)
{
    if (!ptr) return;
    blk *b = (blk *)ptr - 1;
    if (!b->used) return;
    b->used = 0; h_inuse -= b->size;
}
void *codec2_calloc(size_t n, size_t s)
{
    if (s && n > (size_t)-1 / s) return 0;
    void *p = codec2_malloc(n * s);
    if (p) memset(p, 0, n * s);
    return p;
}

#ifdef FDV_OWN_MALLOC
void *malloc(size_t n) { return codec2_malloc(n); }
void *calloc(size_t n, size_t s) { return codec2_calloc(n, s); }
void  free(void *p) { codec2_free(p); }
#endif

#ifdef FDV_RENAMED_MALLOC   /* PC/qemu harness: codec2 built with -Dmalloc=fdv_malloc ... */
void *fdv_malloc(size_t n) { return codec2_malloc(n); }
void *fdv_calloc(size_t n, size_t s) { return codec2_calloc(n, s); }
void  fdv_free(void *p) { codec2_free(p); }
#endif
