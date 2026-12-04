#include "pit.h"
#include "../../io/io.h"

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND  0x43

#define PIT_BASE_FREQUENCY 1193182 // freaky aagh num

static volatile uint64_t pit_ticks = 0;

void PIT_init(uint32_t frequency) {
    if (frequency == 0)
        return;

    uint32_t divisor = PIT_BASE_FREQUENCY / frequency;

    if (divisor < 1)
        divisor = 1;

    if (divisor > 65535)
        divisor = 65535;

    // Channel 0, low/high byte, mode 3, binary.
    outb(PIT_COMMAND, 0x36);

    outb(PIT_CHANNEL0, divisor & 0xFF);
    outb(PIT_CHANNEL0, (divisor >> 8) & 0xFF);
}

void PIT_handler(uint8_t vector) {
    (void)vector;
    pit_ticks++;
}

uint64_t PIT_get_ticks(void) {
    return pit_ticks;
}
