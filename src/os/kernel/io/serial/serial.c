#define COM1 0x3F8

#include "../io.h"
#include "serial.h"

void serial_init() {
    outb(COM1 + 1, 0x00);    // disable interrupts
    outb(COM1 + 3, 0x80);    // enable DLAB
    outb(COM1 + 0, 0x03);    // divisor low (38400 baud)
    outb(COM1 + 1, 0x00);    // divisor high
    outb(COM1 + 3, 0x03);    // 8 bits, no parity, one stop
    outb(COM1 + 2, 0xC7);    // enable FIFO, clear, 14-byte
    outb(COM1 + 4, 0x0B);    // IRQs enabled, RTS/DSR set
}
int serial_ready() {
    return inb(COM1 + 5) & 0x20;
}

void serial_write(char c) {
    while (!serial_ready());
    outb(COM1, c);
}

void serial_print(const char* s) {
    while (*s) serial_write(*s++);
}

void serial_print_hex(uint32_t val){
    char hex[] = "0123456789ABCDEF";
    serial_print("0x");

    for(int i = 28; i >= 0; i -= 4){
        char c = hex[(val >> i) & 0xF];
        serial_write(c);
    }
}

void serial_print_hex64(uint64_t val){
    char hex[] = "0123456789ABCDEF";
    serial_print("0x");

    for(int i = 60; i >= 0; i -= 4){
        char c = hex[(val >> i) & 0xF];
        serial_write(c);
    }
}

void serial_print_dec(uint32_t value){
    char buf[21]; // max uint64_t = 20 digits
    int i = 20;

    buf[i] = '\0';

    if (value == 0) {
        serial_print("0");
        return;
    }

    while (value > 0) {
        buf[--i] = '0' + (value % 10);
        value /= 10;
    }

    serial_print(&buf[i]);
}

void serial_print_hexLN(uint32_t val){
    serial_print_hex(val);
    serial_print("\n");
}

void serial_print_decLN(uint32_t val){
    serial_print_dec(val);
    serial_print("\n");
}

void serial_printLN(const char *s){
    serial_print(s);
    serial_print("\n");
}

void serial_print_hex64LN(uint64_t val){
    serial_print_hex64(val);
    serial_print("\n");
}

void serial_printf(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);

    while (*fmt) {
        if (*fmt != '%') {
            serial_write(*fmt++);
            continue;
        }

        fmt++;

        if (*fmt == '%') {
            serial_write('%');
            fmt++;
            continue;
        }

        bool long_long = false;

        if (*fmt == 'l' && *(fmt + 1) == 'l') {
            long_long = true;
            fmt += 2;
        }

        switch (*fmt) {
            case 's': {
                const char *s = va_arg(args, const char *);
                serial_print(s ? s : "(null)");
                break;
            }

            case 'c': {
                serial_write((char)va_arg(args, int));
                break;
            }

            case 'd':
            case 'i': {
                int32_t val = va_arg(args, int);

                if (val < 0) {
                    serial_write('-');
                    serial_print_dec((uint32_t)(-(int64_t)val));
                } else {
                    serial_print_dec((uint32_t)val);
                }
                break;
            }

            case 'u': {
                serial_print_dec(va_arg(args, uint32_t));
                break;
            }

            case 'x': {
                if (long_long)
                    serial_print_hex64(va_arg(args, uint64_t));
                else
                    serial_print_hex(va_arg(args, uint32_t));
                break;
            }

            case 'p': {
                serial_print("0x");
                serial_print_hex64((uint64_t)(uintptr_t)va_arg(args, void *));
                break;
            }

            default:
                serial_write('%');
                if (long_long)
                    serial_print("ll");
                serial_write(*fmt);
                break;
        }

        fmt++;
    }

    va_end(args);
}

