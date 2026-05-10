
/**
 * @file    log.c
 * @brief   Implementation of the logging module.
 */

#include "log.h"

#include "main.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void log_begin(log_handler* log, UART_HandleTypeDef* huart, const char* identifier, char* buffer, uint16_t buffer_size) {
    log-> huart = huart;
    log-> identifier = identifier; 
    log-> buffer = buffer;
    log-> buffer_size = buffer_size;
    
    log_print_nl(log, 3);
    log_print(log, LOG_NONE, "\033[2J\033[H");
}

void _log_print(log_handler* log, LOG_LEVEL level, const char* format, va_list args) {

    if (log == NULL || log->huart == NULL || log->buffer == NULL || format == NULL) return;

    const char* identifier = log-> identifier;
    UART_HandleTypeDef *log_huart = log-> huart;
    uint8_t has_cr = 0;

    // If first char is a carriage return transmit to uart.
    if (format[0] == '\r') {
        const char* clear_line = "\033[2K\033[1G";
        HAL_UART_Transmit(log_huart, (uint8_t*)clear_line, strlen(clear_line), 1000);
        has_cr = 1;
    }
    // Transmit the log identifier (if any)
    if (identifier != NULL && strlen(identifier) > 0) {
        HAL_UART_Transmit(log_huart, (uint8_t*)identifier, strlen(identifier), 1000);
    }
    
    // Transmit the level prefix
    const char* tag = "";
    uint8_t no_tag = 0;
    switch (level) {
        case LOG_ERROR:   tag = "[\033[31mFAIL\033[0m] "; break;
        case LOG_SUCCESS: tag = "[\033[32mSUCC\033[0m] "; break;
        case LOG_WARNING: tag = "[\033[33mWARN\033[0m] "; break;
        case LOG_INFO:    tag = "[\033[37mINFO\033[0m] "; break;
        case LOG_DEBUG:   tag = "[\033[36mDBUG\033[0m] "; break;
        case LOG_DETAILS: tag = "       "               ; break;
        default:          no_tag = 1; break;
    }
    if (!no_tag) {
        HAL_UART_Transmit(log_huart, (uint8_t*)tag, strlen(tag), 1000);
    }

    // Format the message using a global buffer (vsnprintf prevents buffer overflow)
    int len = vsnprintf(log->buffer, log->buffer_size, format + has_cr, args);

    if (len == 0) return;

    // Transmit the formatted string
    HAL_UART_Transmit(log_huart, (uint8_t*)log->buffer, len, 1000);
}

void log_print(log_handler* log, LOG_LEVEL level, const char* format, ...) {
    va_list args;
    va_start(args, format);
    _log_print(log, level, format, args);
    va_end(args);
}


void log_println(log_handler* log, LOG_LEVEL level, const char* format, ...) {
    va_list args;
    va_start(args, format);
    _log_print(log, level, format, args);
    va_end(args);
    
    HAL_UART_Transmit(log->huart, (uint8_t*)"\r\n", 2, 1000);
}

void log_print_nl(log_handler* log, uint8_t count) {
    for (uint8_t i = 0; i < count; i++) {
        HAL_UART_Transmit(log->huart, (uint8_t*)"\r\n", 2, 1000);
    }
}

void log_saveCursor(log_handler *log) {
    const char* save_cursor = "\033[s";
    HAL_UART_Transmit(log->huart, (uint8_t*)save_cursor, strlen(save_cursor), 1000);
}

void log_restoreCursor(log_handler *log) {
    const char* restore_cursor = "\033[u";
    HAL_UART_Transmit(log->huart, (uint8_t*)restore_cursor, strlen(restore_cursor), 1000);
}