#pragma once

#include "serial/serial.h"

#define LOG(...) serial_printf("[%s:%d] ", __FILE__, __LINE__); serial_printf(__VA_ARGS__); serial_print("\n");
#define LOG_INFO(...) serial_printf("\033[38;5;119m[%s:%d][INFO] ", __FILE__, __LINE__); serial_printf(__VA_ARGS__); serial_print("\033[0m \n");
#define LOG_ERROR(...) serial_printf("\033[38;5;9m[%s:%d][ERROR] ", __FILE__, __LINE__); serial_printf(__VA_ARGS__); serial_print("\033[0m \n");
#define LOG_DEBUG(...) serial_printf("\033[38;5;14m[%s:%d][DEBUG] ", __FILE__, __LINE__); serial_printf(__VA_ARGS__); serial_print("\033[0m \n");