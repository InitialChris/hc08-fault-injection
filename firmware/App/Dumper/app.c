/**
 * @file app.c
 * @brief Memory dumper applet for HC08 microcontrollers.
 * 
 * @details This applet connects to the target MCU via the MON08 interface, 
 *          authenticates using the provided security bytes, and reads the 
 *          specified memory areas. The output is printed to the serial 
 *          console in Motorola S-record (S19) format.
 * 
 *          USAGE:
 *          - Once the memory dump is complete, copy the content printed 
 *            on the serial console between the "DUMP BEGIN" 
 *            and "DUMP END" delimiters.
 *          - Paste it into a plain text file and save it with an `.s19` extension.
 *          - This file can then be directly imported into Ghidra, IDA Pro, 
 *            or other reverse engineering and binary analysis software.
 * 
 */

#include "app.h"
#include "main.h"

#include "log.h"
#include "dwt.h"

#include "mon08.h"
#include "mon08_strings.h"
#include "log_helper.h"

// ####################### User configuration #######################

// Target hardware configuration (pinout, clock, timers, UART, etc.)
#include "mon08_config.h"

// Memory map definitions for various HC08 sub-families
#include "mon08_memory_defs.h"

// Selected memory map for the target chip to dump
#define MEMORY_MAP MC68HC908QY4_memory_map

// Number of bytes per line in the S19 dump (Too small a value can cause terminal overflow)
#define S19_BYTE_PER_LINE 32

// 8-byte security password used to authenticate and unlock the target
uint8_t security_bytes[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// ##################################################################

extern UART_HandleTypeDef UART_DEBUG;
Mon08_HandleTypeDef hmon08 = {0};

log_handler logger = {0};
char log_buffer[256];
uint16_t last_addr_read = 0;

uint8_t dumpMemory(log_handler *logger, Mon08_HandleTypeDef *hmon, const memory_entry_t *entries, uint8_t num_entries, uint16_t *last_addr_read);
uint8_t log_dump_section_s19(log_handler *logger, Mon08_HandleTypeDef *hmon, uint16_t start_addr, uint16_t length, uint16_t *last_addr_read);
#define MEMORY_MAP_SIZE (sizeof(MEMORY_MAP) / sizeof((MEMORY_MAP)[0]))


void app_begin() {
    DWT_Init();
    HAL_Delay(1000);
    
    // Note: The logging system heavily relies on ANSI escape sequences (VT100/xterm) 
    // to format the output, apply colors, and move the cursor (e.g., for the progress bar). 
    // Ensure the use of a serial terminal emulator that supports ANSI escape codes 
    // (like PuTTY, Tera Term, minicom, or a modern VS Code serial terminal). 
    // Otherwise, the console output will be cluttered with raw escape characters like '\033[2F'.
    log_begin(&logger, &UART_DEBUG, NULL, log_buffer, sizeof(log_buffer));
    log_println(&logger, LOG_INFO, "HC08 Dumper - Boot complete");
    
    // Initialize the MON08 module at 4 MHz.
    uint8_t ret = mon08_begin(&hmon08, &hmon08_config, MON08_CLOCK_4MHZ, MON08_CLOCK_MODE_GENERATED);
    log_println(&logger, ret ? LOG_SUCCESS : LOG_ERROR, "HC08 - Init %s", ret ? "ok." : "failed.");
	if (!ret) return;

	// Enable the charge pump connected to the STM32 to force the target into Monitor Mode.
	mon08_setChargePump(&hmon08, 1);

	// Enable target power
    mon08_setPower(&hmon08, MON08_POWER_ON);
	mon08_reset(&hmon08);

	// Perform the authentication
	mon08_auth(&hmon08, security_bytes);
	printAuthStatus(&logger, &hmon08);
	if(hmon08.auth_status != MON08_AUTH_OK) return;
    
    // Dump the memory
    printDumpAreas(&logger, MEMORY_MAP, MEMORY_MAP_SIZE);
    ret = dumpMemory(&logger, &hmon08, MEMORY_MAP, MEMORY_MAP_SIZE, &last_addr_read);
    printDumpSummary(&logger, &hmon08, ret, last_addr_read);

}

void app_loop() {
    
}

uint8_t dumpMemory(log_handler *logger, Mon08_HandleTypeDef *hmon, const memory_entry_t *entries, uint8_t num_entries, uint16_t *last_addr_read) {
    if (hmon == NULL || entries == NULL || num_entries == 0) {
        return 0;
    }
    
    // Timeout to allow time to read the log
    for (int8_t i = 5; i > 0; i--) {
        log_print(logger, LOG_INFO, "\rStarting dump in %d seconds...", i);
        HAL_Delay(1000); 
    }
    
    log_println(logger, LOG_INFO, "\rDump in progress...\r\n");

    log_println(logger, LOG_NONE, "######## DUMP BEGIN ########");
    // Perform the dumps sequentially
    uint8_t success = 1;
    for (uint8_t i = 0; i < num_entries; i++) {
        // Perform the dump and bitwise AND the result
        success &= log_dump_section_s19(logger, hmon, entries[i].start_addr, entries[i].length, last_addr_read);
        
        // Stop immediately on first error to avoid wasting time
        if (!success) {
            break; 
        }
    }

    log_println(logger, LOG_NONE, "\r\n########  DUMP END  ########\r\n");
    return success;
    
}

uint8_t log_dump_section_s19(log_handler *logger, Mon08_HandleTypeDef *hmon, uint16_t start_addr, uint16_t length, uint16_t * last_addr_read) {
    uint16_t i = 0;
    uint8_t byte_per_line = S19_BYTE_PER_LINE;
    uint8_t line_buffer[S19_BYTE_PER_LINE]; // Buffer for the current row

    while (i < length) {
        uint8_t chunk_size = (length - i > byte_per_line) ? byte_per_line : (length - i);
        uint16_t current_addr = start_addr + i;
        
        // Read row from the targer
        uint8_t bytes_read = 0;
        uint8_t status = 0;
        
        // First byte: explicit read to set the Program Counter (PC) on the target
        status = mon08_cmdRead(hmon, &line_buffer[0], current_addr);
        *last_addr_read = current_addr;
        if (status == 0) return 0;
        bytes_read = 1;
        
        // Subsequent bytes: read in pairs using IRead
        while (bytes_read < chunk_size) {
            uint8_t d1, d2;
            status = mon08_cmdIRead(hmon, &d1, &d2);
            *last_addr_read = current_addr + bytes_read;

            // Abort on read error
            if (status == 0) return 0;
            
            // Store first byte of the pair
            line_buffer[bytes_read++] = d1;
            
            // Store second byte only if we still need it for this chunk
            if (bytes_read < chunk_size) {
                line_buffer[bytes_read++] = d2;
            }
        }

        // Format and print s19 record
        // Checksum: [Count] + [AddrH] + [AddrL] + [Data...]
        uint32_t checksum = (chunk_size + 3) + (current_addr >> 8) + (current_addr & 0xFF);
        
        log_print(logger, LOG_NONE, "S1%02X%04X", (chunk_size + 3), current_addr);

        for (uint8_t j = 0; j < chunk_size; j++) {
            checksum += line_buffer[j];
            log_print(logger, LOG_NONE, "%02X", line_buffer[j]);
        }

        checksum = (~checksum) & 0xFF;
        log_println(logger, LOG_NONE, "%02X", (uint8_t)checksum);

        i += chunk_size;
    }
    
    return 1;
}


