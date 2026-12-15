[BITS 64]

push_registers:
    push rax
    push rbx
    push rcx
    push rdx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    ret

pop_registers:
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rdx
    pop rcx
    pop rbx
    pop rax
    ret

global just_pass
just_pass:
    iretq

extern cpu_exception_handler
%macro CPU_EXCEPTION 1
global cpu_exception_%1
cpu_exception_%1:
    cli
    cld

    push rax
    push rbx
    push rcx
    push rdx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov rsi, rsp
    mov edi, %1

    mov edi, %1
    and rsp, -16
    call cpu_exception_handler
    iretq
%endmacro

%assign i 0
%rep 32
    CPU_EXCEPTION i
    %assign i i+1
%endrep

extern SV_handler
global pass_SV

pass_SV:
    cli
    cld

    push rax
    push rbx
    push rcx
    push rdx
    push rbp
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov rdi, rsp

    mov r12, rsp
    and rsp, -16
    call SV_handler
    mov rsp, r12

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbp
    pop rdx
    pop rcx
    pop rbx
    pop rax

    iretq
