#include <stddef.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>

struct blk {
    size_t      size;       // payload bytes, multiple of 16
    struct blk *next;       // physically next
    struct blk *prev;       // physically previous
    int         free;
};                          // 16 bytes on i386

#define HDR        sizeof(struct blk)
#define ALIGN16(x) (((x) + 15u) & ~15u)
#define GROW_MIN   (16u * 1024u)

static struct blk *first, *last;

static struct blk *grow(size_t need) {
    size_t total = ALIGN16(need + HDR);
    if (total < GROW_MIN) total = GROW_MIN;

    void *p = sbrk((int)total);
    if (p == (void *)-1) return NULL;

    struct blk *b = p;
    b->size = total - HDR;
    b->free = 1;
    b->next = NULL;
    b->prev = last;
    if (last) last->next = b; else first = b;
    last = b;

    if (b->prev && b->prev->free) {                     // merge with a free tail
        b->prev->size += HDR + b->size;
        b->prev->next = NULL;
        last = b->prev;
        b = b->prev;
    }
    return b;
}

void *malloc(size_t size) {
    if (size == 0) return NULL;
    size = ALIGN16(size);

    for (;;) {
        for (struct blk *b = first; b; b = b->next) {
            if (!b->free || b->size < size) continue;

            if (b->size >= size + HDR + 16) {           // split off the leftover
                struct blk *n = (struct blk *)((char *)(b + 1) + size);
                n->size = b->size - size - HDR;
                n->free = 1;
                n->prev = b;
                n->next = b->next;
                if (b->next) b->next->prev = n; else last = n;
                b->next = n;
                b->size = size;
            }
            b->free = 0;
            return b + 1;
        }
        if (!grow(size)) return NULL;
    }
}

static void merge_next(struct blk *b) {
    struct blk *n = b->next;
    if (!n || !n->free) return;

    b->size += HDR + n->size;
    b->next = n->next;
    if (n->next) n->next->prev = b; else last = b;
}

void free(void *p) {
    if (!p) return;
    struct blk *b = (struct blk *)p - 1;
    b->free = 1;
    merge_next(b);
    if (b->prev && b->prev->free) merge_next(b->prev);
}

void *calloc(size_t n, size_t size) {
    if (size && n > 0xFFFFFFFFu / size) return NULL;
    void *p = malloc(n * size);
    if (p) memset(p, 0, n * size);
    return p;
}

void *realloc(void *p, size_t size) {
    if (!p) return malloc(size);
    if (size == 0) { free(p); return NULL; }

    struct blk *b = (struct blk *)p - 1;
    if (size <= b->size) return p;

    void *n = malloc(size);
    if (!n) return NULL;
    memcpy(n, p, b->size);
    free(p);
    return n;
}