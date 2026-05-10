/**
 * @file    mon08_uart.h
 * @brief   Bare-metal UART routines for MON08 communication.
 * @details Provides low-level, blocking UART transmission and reception functions 
 *          bypassing the STM32 HAL. These functions are used to ensure strict 
 *          timing and direct hardware register access required by the MON08 protocol.
 */

#ifndef MON08_UART_H
#define MON08_UART_H

#include "main.h"
#include "mon08.h"
#include "dwt.h"

/**
 * @brief Sends a single byte to the HC08 in bare-metal mode
 * @param uart: Uart handle
 * @param data: Byte to be transmitted.
 */
static void _mon08_sendByte(USART_TypeDef *uart, uint8_t data) {

    uart->CR1 &= ~USART_CR1_RE; // Disable RX
    uart->CR1 |= USART_CR1_TE;  // Enable TX

    // Write data on Data Register
    uart->DR = data;

    // Wait for the Transmission Complete flag to be set
    while (!(uart->SR & USART_SR_TC));

    uart->CR1 &= ~USART_CR1_TE; // Disable TX
    uart->CR1 |= USART_CR1_RE;  // Enable RX

    // Clear flags that can be set by glitches during switching
    volatile uint32_t clear_sr = uart->SR;
	volatile uint32_t clear_dr = uart->DR;
	(void)clear_sr;
	(void)clear_dr;
}


/**
 * @brief               Receives a single byte from the HC08 in bare-metal mode
 * @param uart          Uart handle
 * @param data          Pointer to store the received byte
 * @param timeout_us    Timeout in microseconds
 * @return uint8_t 
 */
static uint8_t _mon08_receiveByte(USART_TypeDef *uart, uint8_t* data, uint32_t timeout_us) {

    uint32_t start_tick = DWT->CYCCNT;
    uint32_t timeout_ticks = timeout_us * DWT_GetTicksPerUs();

    // Wait that RXNE (Read Data Register Not Empty) flag is set
    while (!(uart->SR & USART_SR_RXNE)) {
        if ((DWT->CYCCNT - start_tick) > timeout_ticks) {
            return 0; // Timeout
        }
    }

    // Read data from Data Register (Reading the data register clears the RXNE flag)
    *data = uart->DR;
    return 1; // Success
}

#endif