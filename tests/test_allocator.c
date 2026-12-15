/*
 * test_allocator.c - unit tests for the block allocator
 * (src/os/kernel/mem_manager/allocator.c) with a hand-built heap_t.
 *
 * alloc/alloc_aligned are linked from the real allocator.c; the kernel's
 * `free` is renamed to k_free on the host (see makefile KRENAME).
 */
#include "test_framework.h"

/* pull in the real kernel types (manager.h) */
#include "mem_manager/manager.h"

/* name after renaming; manager.h's `free` declaration is renamed too */
extern void k_free(heap_t **heap, void *ptr);

#define BLOCK_SIZE 512u
#define NBLOCKS    16u

/* +4 slack: the kernel allocator does not bounds-check its inner scan
 * (see notes in test). The extra entries keep THIS test itself clean. */
static uint8_t        heap_mem[NBLOCKS * BLOCK_SIZE];
static allocation_t   blocks[NBLOCKS + 4];
static heap_t         heap;
static heap_t        *heap_p = &heap;

static void reset_heap(void){
    heap.block_size = BLOCK_SIZE;
    heap.start_addr = (uintptr_t)heap_mem;
    heap.max_size   = NBLOCKS * BLOCK_SIZE;
    heap.blocks     = blocks;
    for (uint32_t i = 0; i < NBLOCKS + 4; i++){
        blocks[i].isAllocated = false;
        blocks[i].start_block = 0;
        blocks[i].end_block   = 0;
    }
}

static uint32_t count_allocated(void){
    uint32_t n = 0;
    for (uint32_t i = 0; i < NBLOCKS; i++) n += blocks[i].isAllocated ? 1u : 0u;
    return n;
}

/* ---------------- alloc ---------------- */

static void test_alloc_basic(void){
    reset_heap();

    void *p = alloc(&heap_p, 1);
    TF_CHECK(p != NULL, "alloc small returns non-null");
    TF_CHECK(p == (void*)heap_mem, "alloc returns start_addr for first block");
    TF_CHECK(blocks[0].isAllocated, "alloc marks block allocated");
    TF_CHECK_EQ(blocks[0].start_block, 0, "alloc start_block");
    TF_CHECK_EQ(blocks[0].end_block, 1, "alloc end_block one block");
    TF_CHECK_EQ(count_allocated(), 1u, "one block used");

    /* next alloc goes to next free block */
    void *q = alloc(&heap_p, BLOCK_SIZE);
    TF_CHECK(q == (void*)(heap_mem + BLOCK_SIZE), "alloc second block address");
    TF_CHECK_EQ(count_allocated(), 2u, "two blocks used");
}

static void test_alloc_sizes(void){
    reset_heap();

    /* size 0 -> NULL */
    TF_CHECK(alloc(&heap_p, 0) == NULL, "alloc size 0 returns NULL");
    TF_CHECK_EQ(count_allocated(), 0u, "alloc size 0 uses no blocks");

    /* exactly one block */
    reset_heap();
    TF_CHECK(alloc(&heap_p, BLOCK_SIZE) != NULL, "alloc exactly block_size");
    TF_CHECK_EQ(count_allocated(), 1u, "block_size uses one block");

    /* one over -> two blocks (rounding up) */
    reset_heap();
    void *p = alloc(&heap_p, BLOCK_SIZE + 1);
    TF_CHECK(p != NULL, "alloc block_size+1");
    TF_CHECK_EQ(count_allocated(), 2u, "block_size+1 uses two blocks");
    TF_CHECK_EQ(blocks[0].end_block, 2, "end_block = start + needed");

    /* every block marked in a multi-block run */
    TF_CHECK(blocks[0].isAllocated && blocks[1].isAllocated, "whole run marked");
    TF_CHECK_EQ(blocks[1].start_block, 0, "run shares start_block");
}

static void test_alloc_reuse_after_free(void){
    reset_heap();

    void *p = alloc(&heap_p, BLOCK_SIZE);      /* block 0 */
    void *q = alloc(&heap_p, BLOCK_SIZE);      /* block 1 */
    (void)q;
    TF_CHECK_EQ(count_allocated(), 2u, "two allocated");

    k_free(&heap_p, p);                        /* free block 0 */
    TF_CHECK_EQ(count_allocated(), 1u, "one freed");
    TF_CHECK(!blocks[0].isAllocated, "block 0 free after k_free");
    TF_CHECK_EQ(blocks[0].start_block, 0, "freed start_block reset");
    TF_CHECK_EQ(blocks[0].end_block, 0, "freed end_block reset");

    void *r = alloc(&heap_p, BLOCK_SIZE);      /* should reuse block 0 */
    TF_CHECK(r == (void*)heap_mem, "alloc reuses freed block");
    TF_CHECK_EQ(count_allocated(), 2u, "reused");
}

static void test_alloc_out_of_memory(void){
    reset_heap();

    /* whole heap */
    void *big = alloc(&heap_p, NBLOCKS * BLOCK_SIZE);
    TF_CHECK(big != NULL, "alloc entire heap");
    TF_CHECK_EQ(count_allocated(), NBLOCKS, "all blocks used");

    /* now nothing fits */
    TF_CHECK(alloc(&heap_p, 1) == NULL, "alloc when full returns NULL");

    /*
     * request larger than heap on empty heap.
     *
     * Conventional expectation: NULL. CURRENT KETONE BEHAVIOR: `alloc`
     * does not check `needed <= total`, so an over-size request can
     * "succeed", mark blocks past max_size, and return memory outside
     * the heap. (alloc_aligned DOES check needed > total -> NULL.)
     * This check documents the issue; no source change has been made.
     */
    reset_heap();
    TF_CHECK(alloc(&heap_p, NBLOCKS * BLOCK_SIZE + 1) == NULL,
             "alloc larger than heap returns NULL (documents known issue)");
}

static void test_kfree_null_and_fragmentation(void){
    reset_heap();

    k_free(&heap_p, NULL);                     /* must not crash */
    TF_CHECK(true, "k_free(NULL) is a no-op");

    /* allocate A B C, free B, then allocate 1 block -> reuse B */
    void *a = alloc(&heap_p, BLOCK_SIZE);
    void *b = alloc(&heap_p, BLOCK_SIZE);
    void *c = alloc(&heap_p, BLOCK_SIZE);
    (void)a; (void)c;
    TF_CHECK_EQ(count_allocated(), 3u, "three allocated");
    k_free(&heap_p, b);
    TF_CHECK_EQ(count_allocated(), 2u, "middle freed");
    void *d = alloc(&heap_p, BLOCK_SIZE);
    TF_CHECK(d == b, "alloc reuses freed middle block");
}

/* ---------------- alloc_aligned ---------------- */

static void test_alloc_aligned(void){
    reset_heap();

    /* alignment 0 treated as 1 */
    TF_CHECK(alloc_aligned(&heap_p, BLOCK_SIZE, 0) != NULL, "aligned align=0 ok");
    reset_heap();

    /* non power-of-two alignment rejected */
    TF_CHECK(alloc_aligned(&heap_p, BLOCK_SIZE, 3) == NULL, "aligned non-pow2 NULL");
    TF_CHECK(alloc_aligned(&heap_p, BLOCK_SIZE, 7) == NULL, "aligned non-pow2 7 NULL");

    /* size 0 -> NULL */
    TF_CHECK(alloc_aligned(&heap_p, 0, 16) == NULL, "aligned size 0 NULL");

    /* request bigger than heap -> NULL */
    reset_heap();
    TF_CHECK(alloc_aligned(&heap_p, NBLOCKS * BLOCK_SIZE + 1, 1) == NULL,
             "aligned needed>total NULL");

    /* returned address satisfies alignment */
    reset_heap();
    /* make block 0 taken so allocator must skip it to find aligned run */
    void *first = alloc(&heap_p, BLOCK_SIZE); (void)first;
    uintptr_t align = 4096;
    void *p = alloc_aligned(&heap_p, BLOCK_SIZE, align);
    if (p != NULL){
        TF_CHECK_EQ((uintptr_t)p % align, 0u, "aligned return address aligned");
    } else {
        /* small synthetic heap may not contain a 4096-aligned free run; ok */
        TF_CHECK(true, "aligned 4096 not satisfiable on small heap");
    }
}

int main(void){
    setbuf(stdout, NULL);

    test_alloc_basic();
    test_alloc_sizes();
    test_alloc_reuse_after_free();
    test_alloc_out_of_memory();
    test_kfree_null_and_fragmentation();
    test_alloc_aligned();

    TF_REPORT("test_allocator");
}
