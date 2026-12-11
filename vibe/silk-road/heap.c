/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
/* malloc/calloc/free for the VIBE build (the SDK has no heap). Used by the audio flow only:
 * the instrument allocates its voices there, exactly as on the FM-1. First fit, merged on free. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { ARENA = 8u << 20, ALIGN = 16 };
static _Alignas(16) uint8_t arena[ARENA];
typedef struct block { size_t size; size_t used; } block;   /* 16-byte header, size includes it */
static int ready;

static block *at(size_t offset) { return (block *)(arena + offset); }
static void init(void) { at(0)->size = ARENA; at(0)->used = 0; ready = 1; }

void *malloc(size_t n)
{
    if (!ready) init();
    if (!n || n > ARENA) return NULL;
    size_t need = (n + sizeof(block) + ALIGN - 1) & ~(size_t)(ALIGN - 1);
    for (size_t o = 0; o < ARENA; o += at(o)->size) {
        block *b = at(o);
        if (b->used) continue;
        /* merge the free blocks that follow */
        while (o + b->size < ARENA && !at(o + b->size)->used) b->size += at(o + b->size)->size;
        if (b->size < need) continue;
        if (b->size - need >= 64) { at(o + need)->size = b->size - need; at(o + need)->used = 0; b->size = need; }
        b->used = 1;
        return b + 1;
    }
    return NULL;
}
void free(void *p) { if (p) ((block *)p - 1)->used = 0; }
void *calloc(size_t count, size_t size)
{
    if (size && count > (size_t)-1 / size) return NULL;
    void *p = malloc(count * size);
    if (p) memset(p, 0, count * size);
    return p;
}
