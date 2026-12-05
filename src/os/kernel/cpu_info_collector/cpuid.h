#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef struct {
    char name[12+48+2];
    char vendor[13];
    char brand[49];

    uint32_t max_basic_leaf;
    uint32_t max_extended_leaf;

    uint32_t family;
    uint32_t ext_family;
    uint32_t model;
    uint32_t ext_model;
    uint32_t stepping;

    uint32_t logical_processors;
    uint32_t physical_address_bits;
    uint32_t virtual_address_bits;

    struct {
        bool fpu;
        bool sse;
        bool sse2;
        bool sse3;
        bool ssse3;
        bool sse4_1;
        bool sse4_2;
        bool avx;
        bool avx2;
        bool x2apic;
        bool apic;
        bool xsave;
    } features;
} cpu_info_t;

typedef struct {
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
} cpuid_result_t;

cpu_info_t cpuid_get_basic_info();
