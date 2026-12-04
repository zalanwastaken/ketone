#include "apic.h"
#include "apic_types.h"

#include "../../drivers/acpi/acpi.h"
#include "../../utils.h"
#include "../../io/logger.h"
#include "../../mem_manager/manager.h"

#define IA32_APIC_BASE 0x1B

#define APIC_BASE_ENABLE (1ULL << 11)
#define APIC_BASE_X2APIC (1ULL << 10)

static MADT_t *MADT;
static MADT_info_t MADT_info;
static volatile uint32_t *LAPIC;

static bool parse_MADT(MADT_t *MADT, MADT_info_t **ret){
    if (MADT == NULL) {
        return false;
    }

    (*ret)->L_apic_address = MADT->L_apic_address;
    (*ret)->flags = MADT->flags;

    (*ret)->override_count = 0;
    (*ret)->IO_apic_count = 0;

    uint8_t *ptr = MADT->entries;
    uint8_t *end = (uint8_t *)MADT + MADT->header.length;

    while (ptr+sizeof(MADT_entry_t) <= end) {
        MADT_entry_t *entry = (MADT_entry_t *)ptr;

        if (entry->length < sizeof(MADT_entry_t)) {
            return false;
        }

        if (ptr + entry->length > end) {
            return false;
        }

        switch (entry->type) {
            case 0: {
                break; //? local APIC not storing yet
            }
            case 1: {
                if (entry->length < sizeof(MADT_IO_apic_t))
                    return NULL;

                if ((*ret)->IO_apic_count < MADT_MAX_IOAPICS) {
                    (*ret)->IO_apics[(*ret)->IO_apic_count++] = *(MADT_IO_apic_t*)ptr;
                }
                break;
            }

            case 2: {
                if (entry->length < sizeof(MADT_iso_t))
                    return false;

                if ((*ret)->override_count < MADT_MAX_ISO) {
                    (*ret)->overrides[(*ret)->override_count++] = *(MADT_iso_t *)ptr;
                }
                break;
            }

            case 5: {
                if (entry->length < sizeof(MADT_L_apic_override_t))
                    return NULL;

                MADT_L_apic_override_t *override = (MADT_L_apic_override_t *)ptr;

                (*ret)->L_apic_address = override->address;
                break;
            }

            default: {
                LOG_ERROR("APIC: Unhandled type in MADT: %x", entry->type);
            }
        }

        ptr += entry->length;
    }

    return true;
}

static inline uint64_t rdmsr(uint32_t msr) {
    uint32_t low, high;

    asm volatile(
        "rdmsr"
        : "=a"(low), "=d"(high)
        : "c"(msr)
    );

    return ((uint64_t)high << 32) | low;
}

static inline void wrmsr(uint32_t msr, uint64_t value) {
    uint32_t low = (uint32_t)value;
    uint32_t high = (uint32_t)(value >> 32);

    asm volatile(
        "wrmsr"
        :
        : "c"(msr), "a"(low), "d"(high)
    );
}

bool L_APIC_init(uint64_t physical_address) {
    uint64_t apic_msr = rdmsr(IA32_APIC_BASE);

    if (apic_msr & APIC_BASE_X2APIC) {
        LOG_ERROR("APIC: x2APIC currently enabled; unsupported");
        return false;
    }

    // Ensure the APIC address is page-aligned.
    if (physical_address & 0xFFF) {
        return false;
    }

    // Configure the physical base and enable xAPIC.
    apic_msr &= ~0x000FFFFFFFFFF000ULL;
    apic_msr |= physical_address;
    apic_msr |= APIC_BASE_ENABLE;

    wrmsr(IA32_APIC_BASE, apic_msr);

    // Identity mapping is currently used by Ketone.
    LAPIC = (volatile uint32_t *)(uintptr_t)physical_address;

    LOG_INFO("APIC: Local APIC enabled");

    return true;
}

bool APIC_init() {
    rsdt_header_t *MADT_acpi = ACPI_get_table("APIC");
    if (MADT_acpi == NULL) {
        LOG_ERROR("APIC: table not found");
        halt();
    }

    MADT = kalloc(MADT_acpi->length);
    memcpy(MADT_acpi, MADT, MADT_acpi->length);

    memset(&MADT_info, 0, sizeof(MADT_info_t));
    MADT_info_t *MADT_info_ptr = &MADT_info;
    bool success = parse_MADT(MADT, &MADT_info_ptr);
    if (!success) {
        LOG_ERROR("APIC: MADT parse failed");
        halt();
    }

    for (uint16_t i = 0; i<MADT_info.IO_apic_count; i++) {
        LOG_INFO("IO APIC: #%u  %llx  %llx", i, (uint64_t)MADT_info.IO_apics[i].IO_apic_id, (uint64_t)MADT_info.IO_apics[i].address);
    }

    LOG_INFO("LOCAL APIC: %llx", MADT_info.L_apic_address);

    L_APIC_init(MADT_info.L_apic_address);

    return true;
}
