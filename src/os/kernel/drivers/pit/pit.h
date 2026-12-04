#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

void PIT_init(uint32_t frequency);
uint64_t PIT_get_ticks(void);
void PIT_handler(uint8_t vector);
