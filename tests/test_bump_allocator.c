/*
 * test_bump_allocator.c - unit tests for bump_alloc / bump_alloc_aligned
 * (src/os/kernel/mem_manager/bump_allocator.c).
 *
 * The bump allocator only computes addresses; it never dereferences
 * memory, so the test uses a synthetic address range.
 */
#include "test_framework.h"
#include "mem_manager/manager.h"

#define HEAP_BASE 0x10000ull
#define HEAP_SIZE 0x1000ull

static bump_heap_t heap;
static bump_heap_t *heap_p = &heap;

static void reset_heap(void){
    heap.start = HEAP_BASE;
    heap.next  = HEAP_BASE;
    heap.size  = HEAP_SIZE;
}

int main(void){
    setbuf(stdout, NULL);

    /* ---- size 0 -> NULL ---- */
    reset_heap();
    TF_CHECK(bump_alloc(&heap_p, 0) == NULL, "bump size 0 NULL");
    TF_CHECK(bump_alloc_aligned(&heap_p, 0, 16) == NULL, "bump aligned size 0 NULL");
    TF_CHECK_EQ_U64(heap.next, HEAP_BASE, "size 0 does not advance");

    /* ---- basic allocation advances next ---- */
    reset_heap();
    void *a = bump_alloc(&heap_p, 16);
    TF_CHECK_EQ_U64((uintptr_t)a, HEAP_BASE, "first alloc at base");
    TF_CHECK_EQ_U64(heap.next, HEAP_BASE + 16, "next advanced by size");
    void *b = bump_alloc(&heap_p, 16);
    TF_CHECK_EQ_U64((uintptr_t)b, HEAP_BASE + 16, "second alloc after first");

    /* ---- alignment ---- */
    reset_heap();
    (void)bump_alloc(&heap_p, 1);                 /* next = base+1 */
    void *c = bump_alloc_aligned(&heap_p, 8, 16); /* round next up to base+16 */
    TF_CHECK_EQ_U64((uintptr_t)c % 16, 0u, "aligned return address");
    TF_CHECK_EQ_U64((uintptr_t)c, HEAP_BASE + 16, "aligned rounds next up");
    TF_CHECK_EQ_U64(heap.next, HEAP_BASE + 24, "next advanced past alloc");

    /* align 0 treated as 1 */
    reset_heap();
    TF_CHECK(bump_alloc_aligned(&heap_p, 1, 0) != NULL, "align 0 ok");

    /* non power-of-two alignment rejected */
    reset_heap();
    TF_CHECK(bump_alloc_aligned(&heap_p, 8, 3) == NULL, "non-pow2 align NULL");
    TF_CHECK_EQ_U64(heap.next, HEAP_BASE, "rejected align does not advance");

    /* ---- exhaustion ---- */
    reset_heap();
    TF_CHECK(bump_alloc(&heap_p, HEAP_SIZE) != NULL, "alloc entire heap");
    TF_CHECK(bump_alloc(&heap_p, 1) == NULL, "alloc past end NULL");
    TF_CHECK_EQ_U64(heap.next, HEAP_BASE + HEAP_SIZE, "next at end");

    /* alloc that would exceed end -> NULL, no advance */
    reset_heap();
    (void)bump_alloc(&heap_p, HEAP_SIZE - 8);
    uint64_t before = heap.next;
    TF_CHECK(bump_alloc(&heap_p, 16) == NULL, "alloc overflowing end NULL");
    TF_CHECK_EQ_U64(heap.next, before, "failed alloc does not advance");

    TF_REPORT("test_bump_allocator");
}
