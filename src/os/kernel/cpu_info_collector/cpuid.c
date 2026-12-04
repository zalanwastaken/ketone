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

    LOG_DEBUG("%s", ret.name);

    return ret;
}
