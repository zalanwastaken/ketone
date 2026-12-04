#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "../../drivers/acpi/acpi.h"

#define MADT_MAX_IOAPICS 8
#define MADT_MAX_ISO     16

typedef struct __attribute__((packed)) {
    rsdt_header_t header;

    uint32_t L_apic_address;
    uint32_t flags;

    uint8_t entries[];
} MADT_t;

typedef struct __attribute__((packed)) {
    uint8_t type;
    uint8_t length;
} MADT_entry_t;

// Type 0: Processor Local APIC
typedef struct __attribute__((packed)) {
    MADT_entry_t header;
    uint8_t processor_id;
    uint8_t apic_id;
    uint32_t flags;
} MADT_L_apic_t;


// Type 1: I/O APIC
typedef struct __attribute__((packed)) {
    MADT_entry_t header;
    uint8_t IO_apic_id;
    uint8_t reserved;
    uint32_t address;
    uint32_t gsi_base;
} MADT_IO_apic_t;


// Type 2: Interrupt Source Override
typedef struct __attribute__((packed)) {
    MADT_entry_t header;
    uint8_t bus;
    uint8_t source;
    uint32_t gsi;
    uint16_t flags;
} MADT_iso_t;

// Type 5: Local APIC Address Override
typedef struct __attribute__((packed)) {
    MADT_entry_t header;
    uint16_t reserved;
    uint64_t address;
} MADT_L_apic_override_t;

typedef struct {
    uint64_t L_apic_address;

    MADT_IO_apic_t IO_apics[MADT_MAX_IOAPICS];
    uint8_t IO_apic_count;

    MADT_iso_t overrides[MADT_MAX_ISO];
    uint8_t override_count;

    uint32_t flags;
} MADT_info_t;
