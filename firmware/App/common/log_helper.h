#ifndef LOG_HELPER_H
#define LOG_HELPER_H

#include "app.h"
#include "dwt.h"
#include "mon08.h"
#include "log.h"
#include "mon08_config.h"
#include "mon08_strings.h"
#include "mon08_memory_defs.h"
#include "main.h"
#include <stdint.h>

static inline void printMon08Info(log_handler *logger, Mon08_HandleTypeDef *hmon) {
	log_println(logger, LOG_INFO, "HC08 - Status:");
	log_println(logger, LOG_DETAILS, "Clock:\t\t %lu Hz", hmon->state_clockFreq);
	log_println(logger, LOG_DETAILS, "Baud rate:\t %lu bps", hmon->state_mon08Baudrate);
	log_println(logger, LOG_DETAILS, "Power:\t\t %s", power_strings(hmon->state_power));
	log_println(logger, LOG_DETAILS, "Charge pump:\t %s", hmon->state_chargePump ? "ON" : "OFF");
	log_print_nl(logger, 1);
}

static inline void printGlitchParameters(log_handler *logger, Mon08_GlitchConfig_t *config) {
    uint32_t ticks_per_us = DWT_GetTicksPerUs();

    uint32_t min_delay_ns = (uint32_t)(((uint64_t)config->delay_ticks_min * 1000) / ticks_per_us);
    uint32_t max_delay_ns = (uint32_t)(((uint64_t)config->delay_ticks_max * 1000) / ticks_per_us);

    uint32_t min_width_ns = (uint32_t)(((uint64_t)config->width_ticks_min * 1000) / ticks_per_us);
    uint32_t max_width_ns = (uint32_t)(((uint64_t)config->width_ticks_max * 1000) / ticks_per_us);

    log_println(logger, LOG_INFO, "Glitch sweep parameters:");
    
    log_println(logger, LOG_DETAILS, 
                "Delay range: %7lu - %7lu ticks (%lu.%03lu - %lu.%03lu us) [step: %3lu ticks]",
                config->delay_ticks_min, config->delay_ticks_max, 
                min_delay_ns / 1000, min_delay_ns % 1000,
                max_delay_ns / 1000, max_delay_ns % 1000,
                config->delay_ticks_step);

    log_println(logger, LOG_DETAILS, 
                "Width range: %7lu - %7lu ticks (%lu.%03lu - %lu.%03lu us) [step: %3lu ticks]",
                config->width_ticks_min, config->width_ticks_max, 
                min_width_ns / 1000, min_width_ns % 1000,
                max_width_ns / 1000, max_width_ns % 1000,
                config->width_ticks_step);

    log_print_nl(logger, 1);
}

static inline void printGlitchSummary(log_handler *logger, Mon08_HandleTypeDef *hmon){

    uint32_t total_elapsed_ms = HAL_GetTick();
	uint32_t final_sec = total_elapsed_ms / 1000;

    log_print_nl(logger, 1);

    uint8_t logLevel;
    switch (hmon->glitch_status){
        case MON08_GLITCH_SUCCESSFUL:
            logLevel = LOG_SUCCESS;
            break;
        case MON08_GLITCH_UNSUCCESSFUL:
            logLevel = LOG_WARNING;
            break;
        default:
            logLevel = LOG_ERROR;
            break;
    }

    log_println(logger, logLevel, "Glitcher status: %s", glitch_status_strings(hmon->glitch_status));

    if (logLevel == LOG_ERROR) {
		log_print_nl(logger, 1);
		return;
	}

    log_println(logger, LOG_INFO,    "Glitch summary:");
    log_println(logger, LOG_DETAILS, "Total Time Elapsed : %02lu:%02lu.%03lu",
        	    final_sec / 60, final_sec % 60, total_elapsed_ms % 1000);
    
    log_println(logger, LOG_DETAILS, "Total Attempts     : %lu",
			    hmon->glitch_counters.total);
	
	uint32_t ticks_per_us = DWT_GetTicksPerUs();

	uint32_t delay_us = hmon->glitch_delay_ticks / ticks_per_us;
	uint32_t delay_us_ns = (hmon->glitch_delay_ticks % ticks_per_us) * 1000 / ticks_per_us;
	uint32_t width_us = hmon->glitch_width_ticks / ticks_per_us;
	uint32_t width_us_ns = (hmon->glitch_width_ticks % ticks_per_us) * 1000 / ticks_per_us;

    log_println(logger, LOG_DETAILS,
                "Delay: %6lu ticks (%lu.%03lu us)", 
		        hmon->glitch_delay_ticks, delay_us, delay_us_ns);

    log_println(logger, LOG_DETAILS,
                "Width: %6lu ticks (%lu.%03lu us)", 
		        hmon->glitch_width_ticks, width_us, width_us_ns);

	log_print_nl(logger, 1);
}

static inline void printGlitchProgress(log_handler *logger, Mon08_HandleTypeDef *hmon) {
    Mon08_AttackCounters_t *cnt = &hmon->glitch_counters;
    
    // Calculate MM:SS for total elapsed time
    uint32_t total_elapsed_ms = HAL_GetTick();
    uint32_t elapsed_sec = total_elapsed_ms / 1000;
    uint32_t elapsed_min = elapsed_sec / 60;
    elapsed_sec = elapsed_sec % 60;

	// \033[2F : Moves the cursor UP by 2 lines and to the beginning of the line
    // \033[K  : Clears the line from the cursor to the end
	log_print(logger, LOG_NONE, 
              "\033[2F\033[K");

    log_print(logger, LOG_DETAILS, 
        "RUN TIME: %02lu:%02lu | DELAY: %-6lu ticks | WIDTH: %-3lu ticks\r\n",
        elapsed_min, elapsed_sec, 
        hmon->glitch_delay_ticks, hmon->glitch_width_ticks);


    // Row 9: Attack Counters
	log_print(logger, LOG_NONE, "\033[K");
    log_print(logger, LOG_DETAILS,
        "TOT:%-5lu | BG-C:%-4lu | BG-E:%-4lu | AG-C:%-4lu | AG-E:%-4lu | NO_BRK:%-4lu | TO_BRK:%-4lu | RD-KO:%-4lu | UNAUTH:%-4lu | AUTH:%-4lu\r\n",
        cnt->total,
        cnt->bg_com_failed,
        cnt->bg_echo_failed,
        cnt->ag_com_failed,
        cnt->ag_echo_failed,
        cnt->no_break,
        cnt->break_timeout,
		cnt->read_failed,
		cnt->unauthorized,
        cnt->authorized);
}

static inline void printSecurityBytes(log_handler *logger, uint8_t *bss) {
	log_println(logger, LOG_INFO, "Security bytes:");
	
	log_println(logger, LOG_DETAILS, "  ADDR   | F6 F7 F8 F9 FA FB FC FD");
	log_println(logger, LOG_DETAILS, "---------|-------------------------");

	log_print(logger, LOG_DETAILS,   "  FFF6   | \033[36m%02X %02X %02X %02X %02X %02X %02X %02X\033[0m",
            bss[0], bss[1], bss[2], bss[3], bss[4], bss[5], bss[6], bss[7]);
    log_print_nl(logger, 2);    

	log_print(logger, LOG_DETAILS,   "const uint8_t security_bytes[8] = { 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X };",
            bss[0], bss[1], bss[2], bss[3], bss[4], bss[5], bss[6], bss[7]);
	log_print_nl(logger, 3);
}

static inline void printAuthStatus(log_handler *logger, Mon08_HandleTypeDef *hmon){

    LOG_LEVEL level;
    switch (hmon->auth_status){
        case MON08_AUTH_OK:
            level = LOG_SUCCESS;
            break;
        case MON08_AUTH_UNAUTHORIZED:
            level = LOG_WARNING;
            break;
        default:
            level = LOG_ERROR;
            break;
    }

    log_print(logger, level, "HC08 - Auth: %s", auth_status_strings(hmon->auth_status));

    if (hmon->auth_status == MON08_AUTH_COM_FAILED){
        log_println(logger, LOG_NONE, " (%s)", status_strings(hmon->status_tx));
    }
}

static inline void printDumpStatus(log_handler *logger, uint32_t total_bytes, uint32_t bytes_dumped) {
    uint32_t elapsed_sec = total_bytes / bytes_dumped;
    uint32_t elapsed_min = elapsed_sec / 60;
    elapsed_sec = elapsed_sec % 60;

    // \033[2F : Moves the cursor UP by 2 lines and to the beginning of the line
    // \033[K  : Clears the line from the cursor to the end
	log_print(logger, LOG_NONE, 
              "\033[2F\033[K");

    log_print(logger, LOG_DETAILS, 
        "RUN TIME: %02lu:%02lu | BYTES: %-6lu/%-6lu\r\n",
        elapsed_min, elapsed_sec, bytes_dumped, total_bytes);
}

static inline void printDumpSummary(log_handler *logger, Mon08_HandleTypeDef *hmon, uint8_t success, uint16_t last_addr_read) {
    if (success) {
        log_println(logger, LOG_SUCCESS, "Memory dump completed successfully!");
    } else {
        log_println(logger, LOG_ERROR, "Error reading address 0x%04X (%s)", last_addr_read, status_strings(hmon->status_tx));
        log_println(logger, LOG_ERROR, "Memory dump failed!");
    }   
}           

void printDumpAreas(log_handler *logger, memory_entry_t *entries, uint8_t num_entries) {
    log_println(logger, LOG_INFO, "Dumping memory areas:");

    // Log the details of each section before starting the S19 stream
    for (uint8_t i = 0; i < num_entries; i++) {
        uint16_t end_addr = entries[i].start_addr + entries[i].length - 1;
        log_println(logger, LOG_DETAILS, "- %s\033[30G0x%04X - 0x%04X (%u bytes)",
                    entries[i].name,entries[i].start_addr, end_addr, entries[i].length);
    }

}
#endif