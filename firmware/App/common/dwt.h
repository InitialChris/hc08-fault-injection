/**
 * @file    dwt.h
 * @brief   ARM Cortex-M DWT (Data Watchpoint and Trace) timing utilities.
 * @details Leverages the hardware cycle counter to provide high-resolution, 
 *          non-interrupt-driven microsecond delays and precise pulse measurement 
 *          routines.
 */

#ifndef DWT_H
#define DWT_H

//#include "cmsis_gcc.h"
#include "main.h"
#include <stdint.h>

/**
 * @brief    Get the number of CPU cycles per microsecond.
 * @details  This function require only one division the first time it is called.
 *           Subsequent calls will return the cached value.
 * @return   Number of CPU cycles per microsecond.
 */
static inline uint32_t DWT_GetTicksPerUs(void) {

    static uint32_t ticks = 0; 
    
    if (ticks == 0) {
        ticks = SystemCoreClock / 1000000U;
    }
    return ticks;
}

/**
 * @brief  Initializes the DWT Cycle Counter.
 * @note   Must be called once at startup (e.g., in main).
 */
static inline void DWT_Init(void) {
    // Enable TRC (Trace) to allow access to DWT registers
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    // Unlock DWT (sometimes needed on certain Cortex-M4, but harmless here)
    // DWT->LAR = 0xC5ACCE55;

    // Reset and enable the cycle counter
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    (void)DWT_GetTicksPerUs();
}

/**
 * @brief  Returns the current CPU cycle count.
 */
#define DWT_GetTick() (DWT->CYCCNT)

/**
 * @brief    Delay for a given number of microseconds.
 * @details  Equivalent to Arduino's delayMicroseconds().
 * @param    ticks: Number of microseconds to delay.
*/
static inline void DWT_DelayUs(uint32_t delay_us) {
    uint32_t start_tick = DWT->CYCCNT;
    uint32_t timeout_ticks = delay_us * DWT_GetTicksPerUs();

    while ((DWT->CYCCNT - start_tick) < timeout_ticks) {
        __NOP();
    }
}

/**
 * @brief  Measures the duration of a pulse (HIGH or LOW) on the data line.
 * @param  gpio:        GPIO port
 * @param  pin:         GPIO pin
 * @param  state:       The pin state to measure (GPIO_PIN_SET or GPIO_PIN_RESET).
 * @param  timeout1_us: Max time to wait for the pulse to start.
 * @param  timeout2_us: Max time to wait for the pulse to end.
 * @return              Duration of the pulse in microseconds, or 0 if timeout occurred.
 */
static inline uint32_t DWT_pulseIn(GPIO_TypeDef *gpio, uint16_t pin, GPIO_PinState state, uint32_t timeout1_us, uint32_t timeout2_us)
{
    
    uint32_t start_ticks = DWT_GetTick();
    uint32_t timeout_ticks = timeout1_us * DWT_GetTicksPerUs();
    uint32_t pulse_start = 0;

    // 1. Wait for the pulse to start (reach the 'state' level)
    while (HAL_GPIO_ReadPin(gpio, pin) != state)
    {
        if ((DWT_GetTick() - start_ticks) > timeout_ticks)
        {
            return 0; // Timeout waiting for pulse start
        }
    }

    // 2. Pulse started, record start time
    pulse_start = DWT_GetTick();
    timeout_ticks = timeout2_us * DWT_GetTicksPerUs();

    // 3. Measure pulse duration (wait while pin is still in 'state')

    while (HAL_GPIO_ReadPin(gpio, pin) == state)
    {
        if ((DWT_GetTick() - pulse_start) > timeout_ticks)
        {
            return UINT32_MAX; // Timeout occurred
        }
    }

    // 4. Calculate and return duration in microseconds
    return (DWT_GetTick() - pulse_start) / DWT_GetTicksPerUs();
}

#endif