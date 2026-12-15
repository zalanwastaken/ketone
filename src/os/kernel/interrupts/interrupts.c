#include "interrupts.h"
#include "extern_defs.h"
#include "apic/apic.h"

#include "../io/io.h"
#include "../utils.h"
#include "../cpu_info_collector/cpuid.h"
#include "../io/logger.h"
#include "../mem_manager/manager.h"

static const char *exception_names[32] = {
    "Division Error",             // 0
    "Debug",                      // 1
    "Non-Maskable Interrupt",     // 2
    "Breakpoint",                 // 3
    "Overflow",                   // 4
    "Bound Range Exceeded",       // 5
    "Invalid Opcode",             // 6
    "Device Not Available",       // 7
    "Double Fault",               // 8
    "Coprocessor Segment Overrun",// 9
    "Invalid TSS",                // 10
    "Segment Not Present",        // 11
    "Stack-Segment Fault",        // 12
    "General Protection Fault",   // 13
    "Page Fault",                 // 14
    "Reserved",                   // 15
    "x87 Floating-Point Exception",// 16
    "Alignment Check",            // 17
    "Machine Check",              // 18
    "SIMD Floating-Point Exception",// 19
    "Virtualization Exception",   // 20
    "Control Protection Exception",// 21
    "Reserved",                   // 22
    "Reserved",                   // 23
    "Reserved",                   // 24
    "Reserved",                   // 25
    "Reserved",                   // 26
    "Reserved",                   // 27
    "Hypervisor Injection Exception",// 28
    "VMM Communication Exception",// 29
    "Security Exception",         // 30
    "Reserved"                    // 31
};

typedef struct {
    uint64_t r15, r14, r13, r12;
    uint64_t r11, r10, r9, r8;
    uint64_t rdi, rsi, rbp, rdx;
    uint64_t rcx, rbx, rax;
} interrupt_frame_t;

static idt_entry_t IDT[256];
static idtr_t IDTR;

static inline uint64_t read_cr0(void) {
    uint64_t value;
    asm volatile("mov %%cr0, %0" : "=r"(value));
    return value;
}

static inline uint64_t read_cr2(void) {
    uint64_t value;
    asm volatile("mov %%cr2, %0" : "=r"(value));
    return value;
}

static inline uint64_t read_cr3(void) {
    uint64_t value;
    asm volatile("mov %%cr3, %0" : "=r"(value));
    return value;
}

static inline uint64_t read_cr4(void) {
    uint64_t value;
    asm volatile("mov %%cr4, %0" : "=r"(value));
    return value;
}

typedef struct {
    uint64_t previous_rbp;
    uint64_t return_address;
} stack_frame_t;

void stack_trace(uint64_t rbp) {
    LOG_ERROR("<- STACK TRACE: ->");

    for (int i = 0; i < 16; i++) {
        if (!rbp || (rbp & 0x7)) break;

        stack_frame_t *frame = (stack_frame_t *)rbp;

        uint64_t next = frame->previous_rbp;
        uint64_t ret = frame->return_address;

        if (ret == 0x0000) {
            LOG_ERROR("  #%d  <invalid>", i);
            break;
        }

        LOG_ERROR("  #%d  %llx", i, ret);

        if (next <= rbp) break;
        rbp = next;
    }
}

void cpu_exception_handler(uint8_t exception, interrupt_frame_t *reg) {
    LOG_ERROR("----FAULT----");
    if (exception>32) {
        LOG_ERROR("CPU EXCEPTION: %x  unknown exception", exception);
    }else {
        LOG_ERROR("CPU EXCEPTION: %x  %s", exception, exception_names[exception]);
    }
    LOG_ERROR("RAX = %x RBX = %x RCX = %x", reg->rax, reg->rbx, reg->rcx);
    LOG_ERROR("RDI = %x RSI = %x RBP = %x RDX = %x", reg->rdi, reg->rsi, reg->rbp, reg->rdx);
    LOG_ERROR("R11 = %x R10 = %x R9 = %x R8 = %x", reg->r11, reg->r10, reg->r9, reg->r8);
    LOG_ERROR("R15 = %x R14 = %x R13 = %x R12 = %x", reg->r15, reg->r14, reg->r13, reg->r12);
    LOG_ERROR("CR0 = %x CR2 = %x CR3 = %x CR4 = %x", read_cr0(), read_cr2(), read_cr3(), read_cr4());
    stack_trace(reg->rbp);
    LOG_ERROR("----FAULT----");
    halt(); //? or it will return
}

void SV_handler(interrupt_frame_t *reg) {
    LOG_DEBUG("SV caught !");
    halt();
}

static void IDT_set_gate(uint8_t vector, void (*handler)(void), uint8_t attributes, uint8_t ist){
    uint64_t address = (uint64_t)handler;

    IDT[vector].offset_low = address & 0xFFFF;
    IDT[vector].offset_mid = (address >> 16) & 0xFFFF;
    IDT[vector].offset_high = (address >> 32) & 0xFFFFFFFF;

    IDT[vector].selector = 0x10; //? Kernel code segment match from GDT
    IDT[vector].ist = ist & 0x07;
    IDT[vector].attributes = attributes;

    IDT[vector].reserved = 0;
}

void IDT_init(cpu_info_t cpu_info) {
    IDTR.limit = sizeof(IDT) - 1;
    IDTR.base = (uint64_t)&IDT;

    memset(&IDT, 0, sizeof(IDT));

    //* 0x0 to 0x19
    for (uint8_t i = 0; i<32; i++) {
        IDT_set_gate(i, exception_handlers[i], 0x8E, 0);
    }
    //* 0x20 to 0xFF
    for (uint16_t i = 32; i<256; i++) {
        IDT_set_gate(i, just_pass, 0x8E, 0);
    }

    IDT_set_gate(255, pass_SV,0x8E, 0); //? LAPIC_SPURIOUS_VECTOR

    APIC_init(cpu_info);

    IDT_load(&IDTR);

    //? cpu exception
    //asm volatile("int3");
    //? SV catch
    //asm volatile("int $0xFF");
}
