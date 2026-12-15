/*
 * test_memset.c - unit test for kernel memset (src/os/kernel/utils.c)
 *
 * Kept in its own test binary on purpose: a failure here cannot be
 * allowed to take down the rest of the suite.
 *
 * =====================  KNOWN KERNEL BUG  =============================
 * Ketone's memset is currently broken. utils.c reads:
 *
 *     void memset(void *ptr, uint8_t c, size_t n){
 *         for(uint64_t i = (uint64_t)ptr; i < (uint64_t)ptr + n; i++){
 *             ((uint8_t*)ptr)[i] = c;
 *         }
 *     }
 *
 * The loop starts at (uint64_t)ptr instead of 0, and then indexes
 * ((uint8_t*)ptr)[i], i.e. it writes n bytes at address 2*ptr .. 2*ptr+n-1
 * instead of filling ptr[0 .. n-1]. On a hosted build this reliably
 * segfaults; in the kernel it would silently corrupt unrelated memory.
 *
 * This test captures the intended behavior and is expected to FAIL
 * (crash) until the loop is fixed, e.g.:
 *     for (size_t i = 0; i < n; i++) ((uint8_t*)ptr)[i] = c;
 *
 * NOTE: no source change has been made - tests only. Per request,
 * nothing is committed; this is flagged for the maintainer to decide.
 * =====================================================================
 */
#include "test_framework.h"

/* kernel symbol, renamed (see makefile KRENAME) */
extern void k_memset(void *ptr, uint8_t c, size_t n);

int main(void){
    setbuf(stdout, NULL);

    /* case n=0: must not touch memory. (safe even on broken impl) */
    unsigned char guard[8] = {1,2,3,4,5,6,7,8};
    k_memset(guard + 4, 0xFF, 0);
    TF_CHECK(guard[4]==5 && guard[5]==6, "memset n=0 no-op");

    /* intended behavior: fill ptr[0..n-1] with c, touch nothing else */
    unsigned char buf[16];
    for (int i = 0; i < 16; i++) buf[i] = 0xAA;

    printf("test_memset: calling k_memset(buf+4, 0xCD, 4)...\n");
    printf("test_memset: buf=%p, address-it-will-write-to=%p\n",
           (void*)buf, (void*)(uintptr_t)((uintptr_t)(buf + 4) * 2));
    fflush(stdout);

    k_memset(buf + 4, 0xCD, 4);   /* <-- broken impl writes at 2*(buf+4) */

    TF_CHECK(buf[3]==0xAA, "memset leaves byte before region untouched");
    TF_CHECK(buf[4]==0xCD && buf[5]==0xCD && buf[6]==0xCD && buf[7]==0xCD,
             "memset fills region with c");
    TF_CHECK(buf[8]==0xAA, "memset leaves byte after region untouched");

    TF_REPORT("test_memset");
}
