/*
 * test_framework.h - minimal host-side unit test harness for Ketone.
 *
 * No external framework, no extra language. Tests are plain C programs
 * compiled for the build host and linked against host libc; the kernel
 * sources under test are compiled freestanding with a few symbols renamed
 * (see the `test` target in the makefile) so they do not clash with libc.
 */
#pragma once

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

static int tf_tests_run = 0;
static int tf_tests_failed = 0;

/* generic boolean check */
#define TF_CHECK(cond, msg) do {                                     \
    tf_tests_run++;                                                  \
    if (!(cond)) {                                                   \
        tf_tests_failed++;                                           \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));      \
    }                                                                \
} while (0)

/* integer equality check (prints got/want on failure) */
#define TF_CHECK_EQ(actual, expected, msg) do {                      \
    long long tf_a_ = (long long)(actual);                           \
    long long tf_e_ = (long long)(expected);                         \
    tf_tests_run++;                                                  \
    if (tf_a_ != tf_e_) {                                            \
        tf_tests_failed++;                                           \
        printf("FAIL %s:%d: %s (got %lld, want %lld)\n",            \
               __FILE__, __LINE__, (msg), tf_a_, tf_e_);             \
    }                                                                \
} while (0)

/* unsigned 64-bit equality check */
#define TF_CHECK_EQ_U64(actual, expected, msg) do {                  \
    unsigned long long tf_a_ = (unsigned long long)(actual);         \
    unsigned long long tf_e_ = (unsigned long long)(expected);       \
    tf_tests_run++;                                                  \
    if (tf_a_ != tf_e_) {                                            \
        tf_tests_failed++;                                           \
        printf("FAIL %s:%d: %s (got 0x%llx, want 0x%llx)\n",        \
               __FILE__, __LINE__, (msg), tf_a_, tf_e_);             \
    }                                                                \
} while (0)

/* print summary and produce a process exit code for main() */
#define TF_REPORT(name) do {                                         \
    printf("%s: %d checks, %d failed\n",                            \
           (name), tf_tests_run, tf_tests_failed);                  \
    return tf_tests_failed ? 1 : 0;                                 \
} while (0)
