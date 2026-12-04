[BITS 64]

global IDT_load

IDT_load:
    lidt [rdi]
    ret
