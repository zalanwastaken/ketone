#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../cpu_info_collector/cpuid.h"

typedef struct __attribute__((packed)){
    uint16_t offset_low;
    uint16_t selector;
    uint8_t ist;
    uint8_t attributes;
    uint16_t offset_mid;
    uint32_t offset_high;
    uint32_t reserved;
} idt_entry_t;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} idtr_t;

void IDT_init(cpu_info_t cpu_info);
