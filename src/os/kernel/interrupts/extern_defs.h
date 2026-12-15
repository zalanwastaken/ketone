#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>


#define DECLARE_EXCEPTION(n) \
    extern void cpu_exception_##n(void);

DECLARE_EXCEPTION(0)
DECLARE_EXCEPTION(1)
DECLARE_EXCEPTION(2)
DECLARE_EXCEPTION(3)
DECLARE_EXCEPTION(4)
DECLARE_EXCEPTION(5)
DECLARE_EXCEPTION(6)
DECLARE_EXCEPTION(7)
DECLARE_EXCEPTION(8)
DECLARE_EXCEPTION(9)
DECLARE_EXCEPTION(10)
DECLARE_EXCEPTION(11)
DECLARE_EXCEPTION(12)
DECLARE_EXCEPTION(13)
DECLARE_EXCEPTION(14)
DECLARE_EXCEPTION(15)
DECLARE_EXCEPTION(16)
DECLARE_EXCEPTION(17)
DECLARE_EXCEPTION(18)
DECLARE_EXCEPTION(19)
DECLARE_EXCEPTION(20)
DECLARE_EXCEPTION(21)
DECLARE_EXCEPTION(22)
DECLARE_EXCEPTION(23)
DECLARE_EXCEPTION(24)
DECLARE_EXCEPTION(25)
DECLARE_EXCEPTION(26)
DECLARE_EXCEPTION(27)
DECLARE_EXCEPTION(28)
DECLARE_EXCEPTION(29)
DECLARE_EXCEPTION(30)
DECLARE_EXCEPTION(31)

#undef DECLARE_EXCEPTION

static void (*exception_handlers[32])(void) = {
    cpu_exception_0,
    cpu_exception_1,
    cpu_exception_2,
    cpu_exception_3,
    cpu_exception_4,
    cpu_exception_5,
    cpu_exception_6,
    cpu_exception_7,
    cpu_exception_8,
    cpu_exception_9,
    cpu_exception_10,
    cpu_exception_11,
    cpu_exception_12,
    cpu_exception_13,
    cpu_exception_14,
    cpu_exception_15,
    cpu_exception_16,
    cpu_exception_17,
    cpu_exception_18,
    cpu_exception_19,
    cpu_exception_20,
    cpu_exception_21,
    cpu_exception_22,
    cpu_exception_23,
    cpu_exception_24,
    cpu_exception_25,
    cpu_exception_26,
    cpu_exception_27,
    cpu_exception_28,
    cpu_exception_29,
    cpu_exception_30,
    cpu_exception_31
};

extern void IDT_load(idtr_t *IDTR);

extern void just_pass(void);
extern void pass_SV(void);