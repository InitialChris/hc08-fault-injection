/**
 * @file    log.h
 * @brief   UART-based, color-coded logging system API.
 * @details Defines the core structures and routines required to instantiate 
 *          and manage multiple logger instances. It allows application modules 
 *          to format and transmit diagnostic messages with varying severity 
 *          levels (INFO, ERROR, DEBUG, etc.) over a serial interface.
 */
#ifndef LOG_H
#define LOG_H

#include "main.h"
#include <stdint.h>


/// @brief Levels of logging severity/type
typedef enum {
    LOG_NONE,    /**< No tag, used for raw output */
    LOG_DETAILS, /**< (No tag, indentation) - Extra info without prefix */
    LOG_ERROR,   /**< [FAIL] (Red)    - Critical failures or errors */
    LOG_WARNING, /**< [WARN] (Yellow) - Potential issues or alerts */
    LOG_SUCCESS, /**< [SUCC] (Green)  - Successful operations */
    LOG_INFO,    /**< [INFO] (White)  - General information */
    LOG_DEBUG    /**< [DBUG] (Cyan) - Detailed debug data */
} LOG_LEVEL;

/**
 * @brief Handle for a logger instance.
 * * Contains the configuration and resources required
 * for a specific logger, allowing multiple instances (e.g., different 
 * applets or different UARTs) to coexist.
 */
typedef struct {
    char* buffer;               /**< Pointer to the memory area used for string formatting */
    uint16_t buffer_size;       /**< Maximum capacity of the formatting buffer in bytes */
    const char* identifier;     /**< String prefix to identify the source of the log. Can be NULL or empty. */
    UART_HandleTypeDef *huart;  /**< Pointer to the STM32 HAL UART handle used for transmission */
} log_handler;

/**
 * @brief Begin log_handler struct and initialize terminal erasing all screen content and moving cursor to top left
 * @param log         log_handler struct
 * @param huart       huart handle
 * @param identifier  optional identifier to be printed before each log message 
 * @param buffer      buffer used for formatting log messages
 * @param buffer_size size of buffer
 */
void log_begin(log_handler *log, UART_HandleTypeDef *huart, const char* identifier, char* buffer, uint16_t buffer_size);

/**
 * @brief Print log messagge
 * @param log    log_handler struct
 * @param level  log level (NONE, ERROR, WARNING, INFO, DEBUG, SUCCESS, DETAILS) for tag and color
 * @param format printf's arguments
*/
void log_print(log_handler *log, LOG_LEVEL level, const char* format, ...) ;

/**
 * @brief Print log messagge and new line
 * @param log    log_handler struct
 * @param level  log level (NONE, ERROR, WARNING, INFO, DEBUG, SUCCESS, DETAILS) for tag and color
 * @param format printf's arguments
 */
void log_println(log_handler *log, LOG_LEVEL level, const char* format, ...) ;

/**
 * @brief Print new lines
 * @param log   log_handler struct
 * @param count number of new lines
 */
void log_print_nl(log_handler *log, uint8_t count);

/**
 * @brief Save cursor position
 * @param log log_handler struct
 */
void log_saveCursor(log_handler *log);

/**
 * @brief Restore cursor position
 * @param log log_handler struct
 */
void log_restoreCursor(log_handler *log);


#endif
