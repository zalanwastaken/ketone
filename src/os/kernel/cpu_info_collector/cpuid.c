#include "cpuid.h"

#include "../utils.h"
#include "../io/logger.h"

static inline cpuid_result_t cpuid(uint32_t leaf, uint32_t subleaf) {
    cpuid_result_t result;

    asm volatile (
        "cpuid"
        : "=a"(result.eax),
          "=b"(result.ebx),
          "=c"(result.ecx),
          "=d"(result.edx)
        : "a"(leaf),
          "c"(subleaf)
    );
    return result;
}

cpu_info_t cpuid_get_basic_info() {
    cpu_info_t ret;

    cpuid_result_t res_name_vendor = cpuid(0x0, 0x0);
    char name[12+48+2];
    uint32_t name_vendor[] = {res_name_vendor.ebx, res_name_vendor.edx, res_name_vendor.ecx};
    for (uint8_t i = 0; i<sizeof(name_vendor)/sizeof(uint32_t); i++) {
        char *name_part = (char*)&name_vendor[i];
        for (uint8_t f = 0; f<4; f++) {
            name[(i*4)+f] = name_part[f];
        }
    }

    memcpy(name, ret.vendor, sizeof(char)*12);
    ret.vendor[12] = '\0';

    cpuid_result_t result = cpuid(0x80000000, 0);
    if (!(result.eax >= 0x80000004)) {
        LOG_ERROR("No support for band names");
        halt();
    }
    ret.max_extended_leaf = result.eax;

    name[12] = ' ';

    for (uint8_t i = 2; i<5; i++) {
        cpuid_result_t res_name_brand = cpuid(0x80000000+i, 0);
        uint32_t name_vendor[] = {res_name_brand.eax, res_name_brand.ebx, res_name_brand.ecx, res_name_brand.edx};
        for (uint8_t f = 0; f<sizeof(name_vendor)/sizeof(uint32_t); f++) {
            char *name_part = (char*)&name_vendor[f];
            for (uint8_t j = 0; j<4; j++) {
                name[12+((i-2)*16)+(f * 4)+j+1] = name_part[j];
            }
        }
    }

    name[61] = '\0';

    memcpy(name+12, ret.brand, sizeof(char)*48);
    ret.brand[48] = '\0';

    memcpy(name, ret.name, sizeof(name));

    cpuid_result_t leaf1 = cpuid(0x01, 0x00);

    ret.features.fpu    = leaf1.edx & (1u << 0);
    ret.features.apic   = leaf1.edx & (1u << 9);
    ret.features.sse    = leaf1.edx & (1u << 25);
    ret.features.sse2   = leaf1.edx & (1u << 26);

    ret.features.sse3   = leaf1.ecx & (1u << 0);
    ret.features.ssse3  = leaf1.ecx & (1u << 9);
    ret.features.sse4_1 = leaf1.ecx & (1u << 19);
    ret.features.sse4_2 = leaf1.ecx & (1u << 20);
    ret.features.x2apic = leaf1.ecx & (1u << 21);
    ret.features.xsave  = leaf1.ecx & (1u << 26);
    ret.features.avx    = leaf1.ecx & (1u << 28);

    ret.logical_processors = (leaf1.ebx >> 16) & 0xFF;

    cpuid_result_t max_basic = cpuid(0x00, 0x00);

    if (max_basic.eax >= 0x07) {
        cpuid_result_t leaf7 = cpuid(0x07, 0x00);
        ret.features.avx2 = leaf7.ebx & (1u << 5);
    }else {
        LOG_ERROR("Cannot detect support for AVX2");
        ret.features.avx2 = false;
    }
    ret.max_basic_leaf = max_basic.eax;

    cpuid_result_t fam_info = cpuid(0x01, 0);

    ret.stepping = fam_info.eax & 0xF;
    ret.model = (fam_info.eax >> 4) & 0xF;
    ret.family = (fam_info.eax >> 8) & 0xF;

    ret.ext_model = (fam_info.eax >> 16) & 0xF;
    ret.ext_family = (fam_info.eax >> 20) & 0xFF;

    cpuid_result_t leaf8 = cpuid(0x80000008, 0);

    ret.physical_address_bits = leaf8.eax & 0xFF;
    ret.virtual_address_bits = (leaf8.eax >> 8) & 0xFF;

    LOG_DEBUG("================ CPU INFORMATION ================");
    LOG_DEBUG("Name: %s", ret.name);
    LOG_DEBUG("Vendor: %s", ret.vendor);
    LOG_DEBUG("Brand: %s", ret.brand);

    LOG_DEBUG("Max basic leaf: %x", ret.max_basic_leaf);
    LOG_DEBUG("Max extended leaf: %x", ret.max_extended_leaf);

    LOG_DEBUG("Family: %u (Extended: %u)", ret.family, ret.ext_family);
    LOG_DEBUG("Model: %u (Extended: %u)", ret.model, ret.ext_model);
    LOG_DEBUG("Stepping: %u", ret.stepping);

    LOG_DEBUG("Logical processors: %u", ret.logical_processors);
    LOG_DEBUG("Physical address bits: %u", ret.physical_address_bits);
    LOG_DEBUG("Virtual address bits: %u", ret.virtual_address_bits);

    LOG_DEBUG("---------------- CPU FEATURES ----------------");

    LOG_DEBUG("FPU: %s", ret.features.fpu ? "YES" : "NO");
    LOG_DEBUG("SSE: %s", ret.features.sse ? "YES" : "NO");
    LOG_DEBUG("SSE2: %s", ret.features.sse2 ? "YES" : "NO");
    LOG_DEBUG("SSE3: %s", ret.features.sse3 ? "YES" : "NO");
    LOG_DEBUG("SSSE3: %s", ret.features.ssse3 ? "YES" : "NO");
    LOG_DEBUG("SSE4.1: %s", ret.features.sse4_1 ? "YES" : "NO");
    LOG_DEBUG("SSE4.2: %s", ret.features.sse4_2 ? "YES" : "NO");
    LOG_DEBUG("AVX: %s", ret.features.avx ? "YES" : "NO");
    LOG_DEBUG("AVX2: %s", ret.features.avx2 ? "YES" : "NO");
    LOG_DEBUG("x2APIC: %s", ret.features.x2apic ? "YES" : "NO");
    LOG_DEBUG("APIC: %s", ret.features.apic ? "YES" : "NO");
    LOG_DEBUG("XSAVE: %s", ret.features.xsave ? "YES" : "NO");

    LOG_DEBUG("==================================================");

    return ret;
}
