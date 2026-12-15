/*
 * test_utils.c - unit tests for src/os/kernel/utils.c
 *
 * Covers k_strcmp, k_memcmp, k_memcpy.
 * (memset is tested separately in test_memset.c - see note there.)
 *
 * The kernel's own symbols are renamed with -D when compiling utils.c
 * for the host so they don't collide with host libc; here we declare
 * the renamed kernel entry points directly.
 */
#include "test_framework.h"

/* kernel symbols, renamed (see makefile KRENAME) */
extern int  k_strcmp(const char *a, const char *b);
extern int  k_memcmp(const void *a, const void *b, size_t n);
extern void k_memcpy(void *src, void *dest, size_t size);

/* ---------------- strcmp ---------------- */

static void test_strcmp(void){
    TF_CHECK_EQ(k_strcmp("", ""), 0, "strcmp empty strings");
    TF_CHECK_EQ(k_strcmp("abc", "abc"), 0, "strcmp equal");
    TF_CHECK_EQ(k_strcmp("abc", ""), 'a', "strcmp vs empty");
    TF_CHECK_EQ(k_strcmp("", "abc"), -'a', "empty vs strcmp");

    TF_CHECK(k_strcmp("abc", "abd") < 0, "strcmp c < d");
    TF_CHECK(k_strcmp("abd", "abc") > 0, "strcmp d > c");

    /* prefix handling */
    TF_CHECK(k_strcmp("abc", "abcd") < 0, "strcmp shorter prefix first");
    TF_CHECK(k_strcmp("abcd", "abc") > 0, "strcmp longer prefix second");
    TF_CHECK_EQ(k_strcmp("abc", "abcd"), -'d', "strcmp prefix diff value");

    /* case sensitivity */
    TF_CHECK(k_strcmp("A", "a") < 0, "strcmp case sensitive");
    TF_CHECK(k_strcmp("a", "A") > 0, "strcmp case sensitive reverse");

    /* kernel compares as unsigned char */
    TF_CHECK(k_strcmp("\x7f", "\x80") < 0, "strcmp unsigned byte 0x7f < 0x80");
    TF_CHECK(k_strcmp("\x80", "\x7f") > 0, "strcmp unsigned byte 0x80 > 0x7f");
}

/* ---------------- memcmp ---------------- */

static void test_memcmp(void){
    unsigned char a[] = {1, 2, 3, 4, 5};
    unsigned char b[] = {1, 2, 3, 4, 5};
    unsigned char c[] = {1, 2, 9, 4, 5};

    TF_CHECK_EQ(k_memcmp(a, b, sizeof(a)), 0, "memcmp equal");
    TF_CHECK_EQ(k_memcmp(a, b, 0), 0, "memcmp n=0");
    TF_CHECK(k_memcmp(a, c, sizeof(a)) < 0, "memcmp differing byte smaller");
    TF_CHECK(k_memcmp(c, a, sizeof(a)) > 0, "memcmp differing byte larger");

    /* only compares first n bytes */
    TF_CHECK_EQ(k_memcmp(a, c, 2), 0, "memcmp stops at n");

    /* unsigned byte comparison */
    unsigned char hi = 0xFF, lo = 0x01;
    TF_CHECK(k_memcmp(&hi, &lo, 1) > 0, "memcmp unsigned byte");

    /* exact difference value (kernel returns x[i]-y[i]) */
    unsigned char x = 5, y = 2;
    TF_CHECK_EQ(k_memcmp(&x, &y, 1), 3, "memcmp diff value");
}

/* ---------------- memcpy ---------------- */

static void test_memcpy(void){
    char src[8] = "abcdefg";
    char dest[8] = ".......";

    /*
     * NOTE: Ketone's memcpy is NOT standard C order.
     * utils.c defines: void memcpy(void *src, void *dest, size_t size)
     * and copies src -> dest, i.e. FIRST argument into SECOND argument,
     * whereas standard C memcpy is memcpy(dest, src, n).
     * The kernel's own callers use the kernel order. We test what it does.
     */
    k_memcpy(src, dest, 3);
    TF_CHECK(dest[0]=='a' && dest[1]=='b' && dest[2]=='c', "memcpy copies first arg into second");
    TF_CHECK(dest[3]=='.', "memcpy stops at size");
    TF_CHECK(src[0]=='a' && src[3]=='d', "memcpy leaves source untouched");

    /* n = 0 does nothing */
    char dest2[8] = {'.','.','.','.','.','.','.','.'};
    k_memcpy(src, dest2, 0);
    TF_CHECK(dest2[0]=='.' && dest2[7]=='.', "memcpy n=0 no-op");

    /* full copy */
    char dest3[8] = ".......";
    k_memcpy(src, dest3, 7);
    TF_CHECK(dest3[0]=='a' && dest3[6]=='g', "memcpy full length");
}

int main(void){
    setbuf(stdout, NULL);

    test_strcmp();
    test_memcmp();
    test_memcpy();

    TF_REPORT("test_utils");
}
