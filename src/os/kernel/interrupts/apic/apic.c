#include "apic.h"
#include "apic_types.h"

#include "../../drivers/acpi/acpi.h"
#include "../../utils.h"
#include "../../io/logger.h"
#include "../../mem_manager/manager.h"
#include "../../cpu_info_collector/cpuid.h"

#define IA32_APIC_BASE 0x1B

#define APIC_BASE_ENABLE (1ULL << 11)
#define APIC_BASE_X2APIC (1ULL << 10)
#define APIC_BASE_MASK 0x0000000FFFFFF000ULL //? this might look like a magic number and it is exactly that

#define LAPIC_REG_ID       0x020
#define LAPIC_REG_VERSION  0x030
#define LAPIC_REG_TPR      0x080
#define LAPIC_REG_EOI      0x0B0
#define LAPIC_REG_SVR      0x0F0

#define LAPIC_REG_SVR 0x0F0

#define LAPIC_SVR_ENABLE       (1 << 8)
#define LAPIC_SPURIOUS_VECTOR  0xFF

static MADT_t *MADT;
static MADT_info_t MADT_info;
static volatile uint32_t *LAPIC;

static inline uint32_t LAPIC_read(uint32_t offset) {
    return LAPIC[offset / 4];
}

static inline void LAPIC_write(uint32_t offset, uint32_t value) {
    LAPIC[offset / 4] = value;
}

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
                    return false;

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
                    return false;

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

static bool LAPIC_set_base(uint64_t address) {
    if (address & 0xFFF) return false;

    uint64_t apic_base = rdmsr(IA32_APIC_BASE);

    apic_base &= ~APIC_BASE_MASK;
    apic_base |= address & APIC_BASE_MASK;

    wrmsr(IA32_APIC_BASE, apic_base);

    return (rdmsr(IA32_APIC_BASE) & APIC_BASE_MASK) == address;
}


static bool LAPIC_SVR_init(void) {
    uint32_t svr = LAPIC_read(LAPIC_REG_SVR);

    svr &= ~0xFF;
    svr |= LAPIC_SPURIOUS_VECTOR;
    svr |= LAPIC_SVR_ENABLE;

    LAPIC_write(LAPIC_REG_SVR, svr);

    uint32_t readback = LAPIC_read(LAPIC_REG_SVR);

    if ((readback & 0x1FF) != (svr & 0x1FF)) {
        LOG_ERROR("LAPIC SVR initialization failed!");
        return false;
    }

    LOG_INFO("LAPIC SVR initialized! vector: 0x%x", readback & 0xFF);
    return true;
}

static bool L_APIC_init(uint64_t physical_address) {
    uint64_t apic_msr = rdmsr(IA32_APIC_BASE);

    if (apic_msr & APIC_BASE_X2APIC) {
        LOG_ERROR("APIC: x2APIC currently enabled; unsupported");
        return false;
    }

    //? Ensure the APIC address is page-aligned.
    if (physical_address & 0xFFF) {
        return false;
    }

    //? Configure the physical base and enable xAPIC.
    apic_msr &= ~0x000FFFFFFFFFF000ULL;
    apic_msr |= physical_address;
    apic_msr |= APIC_BASE_ENABLE;

    wrmsr(IA32_APIC_BASE, apic_msr);

    LOG_DEBUG("LAPIC phy addr %xll", physical_address);

    //* Identity mapping is currently used by Ketone.
    LAPIC = (volatile uint32_t *)(uintptr_t)physical_address;

    uint32_t id = LAPIC_read(LAPIC_REG_ID);
    uint32_t version = LAPIC_read(LAPIC_REG_VERSION);

    if (!LAPIC_SVR_init()) {
        halt();
    }

    LOG_INFO("APIC: Local APIC enabled");

    LOG_INFO("LAPIC ID: %x", id >> 24);
    LOG_INFO("LAPIC Version: %x", version & 0xFF);
    LOG_INFO("Maximum LVT: %u", (version >> 16) & 0xFF);

    return true;
}

bool APIC_init(cpu_info_t cpu_info) {
    if (!cpu_info.features.apic) {
        return false;
    }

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

    uint64_t new_LAPIC_addr = (uint64_t)k_bump_alloc_aligned(0x1000, 0x1000);
    LAPIC_set_base(new_LAPIC_addr);
    uint64_t LAPIC_addr = MADT_info.L_apic_address;
    LAPIC = (volatile uint32_t*)new_LAPIC_addr;
    uint8_t LAPIC_ver = LAPIC_read(LAPIC_REG_VERSION) & 0xFF;
    bool valid = LAPIC_ver != 0 &&
                 LAPIC_ver != 0xFF;

    //? read the addr and verify it back
    if ((rdmsr(IA32_APIC_BASE) & APIC_BASE_MASK) != new_LAPIC_addr || !valid) {
        LOG_ERROR("LAPIC relocation not supported or unable to relocate LAPIC! using MADT addr");
        //! we also just wasted the bump allocated MMIO region since there is no way to free it
        //TODO fix the issue mentioned above
    }else {
        LAPIC_addr = new_LAPIC_addr;
        LOG_INFO("Relocating LAPIC");
    }

    L_APIC_init(LAPIC_addr);

    return true;
}
