#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "../../cpu_info_collector/cpuid.h"

bool APIC_init(cpu_info_t cpu_info);
