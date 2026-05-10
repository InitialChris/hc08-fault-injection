/**
 * @file    mon08.c
 * @brief   MON08 interface implementation for STM32 MCUs
 */
 
 #include "mon08.h"
 #include "mon08_uart.h"
 #include "dwt.h"
 #include "main.h"
 #include <stdint.h>
 
/**
 * @brief Begin the Mon08 interface. Power and Charge pump is turned off after calling this function.
 * 
 * @param hmon      Mon08 configuration and status structure
 * @param config    Configuration parameters
 * @param freq      Desidered frequency
 * @param mode      Clock generation mode (internally by STM32 or externally by crystal oscillator or function generator)
 * @return          1 if clock and serial are initialized correctly, 0 otherwise.
 */
uint8_t mon08_begin(Mon08_HandleTypeDef *hmon, Mon08_Config_t *config, uint32_t freq, MON08_CLOCK_MODE mode){
	hmon->Init = config;

    // If glitcher module is enabled, initialize it
    #ifdef MON08_ENABLE_GLITCHER
    HAL_GPIO_WritePin(hmon->Init->gpioPort_glitcher, hmon->Init->gpioPin_glitcher, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(hmon->Init->gpioPort_trigger, hmon->Init->gpioPin_trigger, GPIO_PIN_RESET);
    hmon->glitch_status = MON08_GLITCH_IDLE;
    #else
    hmon->glitch_status = MON08_GLITCH_DISABLED;
    #endif

    uint8_t ret = 1;
    mon08_setPower(hmon, MON08_POWER_OFF);
    mon08_setChargePump(hmon, 0);
    ret &= mon08_setClock(hmon, freq, mode);
    ret &= mon08_beginSerial(hmon);
    mon08_beginSend(hmon);

    return ret;
}

/**
 * @brief       Set the clock frequency for the MON08 module
 * @note        You can use MON08_CLOCK_MODE_EXTERNAL even if there is no external clock source to stop the clock generation (e.g., when the target is powered off)
 * @param hmon  Mon08 configuration and status structure
 * @param freq  Clock frequency in Hz (Cannot be 0)
 * @param mode  Clock generation mode (internally by STM32 or externally by crystal oscillator or function generator)
 * @return      1 if the clock was set successfully, 0 if the clock could not be set
 */
uint8_t mon08_setClock(Mon08_HandleTypeDef *hmon, uint32_t freq, MON08_CLOCK_MODE mode) {
	if (hmon == NULL || hmon->Init == NULL) return 0;
    if (freq == 0) return 0;

	TIM_HandleTypeDef *htim = hmon->Init->htim_clock;
    uint32_t ch = hmon->Init->ch_clock;

    if (mode == MON08_CLOCK_MODE_EXTERNAL) {
        // Set PWM to 0, force update and stop the PWM
        __HAL_TIM_SET_COMPARE(htim, ch, 0);
        htim->Instance->EGR = TIM_EGR_UG;
        HAL_TIM_PWM_Stop(htim, ch);
        hmon->state_clockFreq = freq;
        hmon->state_cgmxclkT_us =(1000000.0f/freq)*(4096 + 32);
        return 1;
    }

    // Check if the frequency is perfectly achievable
    if ((hmon->Init->htim_clock_APBx_freq % ((htim->Instance->PSC + 1) * freq)) != 0) {
        //return 0; 
    }
    
    // Calculate the new ARR value:
    // ARR = APBx clock frequency / ((PSC + 1) * freq_Hz) - 1
    uint32_t arr = (hmon->Init->htim_clock_APBx_freq / ((htim->Instance->PSC + 1) * freq)) - 1;
    uint32_t real_freq = hmon->Init->htim_clock_APBx_freq / (arr + 1);

    // Safety check for timer bit-depth
    uint32_t max_arr = IS_TIM_32B_COUNTER_INSTANCE(htim->Instance) ? 0xFFFFFFFFU : 0xFFFFU;
    if (arr == 0 || arr > max_arr) {
        return 0;
    }

    // Calculate the new CCR value for 50% duty cycle:
    // CCR(50%) = (arr + 1) / 2
    uint32_t ccr = (arr + 1) / 2;

    // Apply the new values
    __HAL_TIM_SET_AUTORELOAD(htim, arr);
    __HAL_TIM_SET_COMPARE(htim, ch, ccr);
    
    // Synchronize and start
    htim->Instance->EGR = TIM_EGR_UG;
    HAL_TIM_PWM_Start(htim, ch);
    hmon->state_clockFreq = real_freq;
    hmon->state_cgmxclkT_us = (1000000.0f/real_freq)*(4096 + 32);

    // Remember to call mon08_beginSerial() afterwards if the clock is changed
    return 1;
}

/**
 * @brief Initialize MON08 serial interface with the target baud rate based on the current clock frequency
 * @param hmon  Mon08 configuration and status structure
 * @return      1 if the serial interface was initialized successfully, 0 if the interface could not be initialized or baud rate is 0
 */
uint8_t mon08_beginSerial(Mon08_HandleTypeDef *hmon) {
    if (hmon == NULL || hmon->Init == NULL) return 0;

    UART_HandleTypeDef *huart_mon = hmon->Init->huart_mon;

    // Update monitor baud rate
    uint32_t target_baud = hmon->state_clockFreq / MON08_UART_PRESCALER / MON08_BUS_FREQUENCY_PRESCALER;
    if (target_baud == 0) return 0;

    huart_mon->Init.BaudRate = target_baud;

    if (HAL_HalfDuplex_Init(huart_mon) != HAL_OK) {
        return 0;
    }

    __HAL_UART_CLEAR_PEFLAG(huart_mon);

    float bit_time_us = 1000000.0f / (float)target_baud;
    hmon->bit_duration_us = bit_time_us;

    // After sending the 8 safety bytes, a 10-bit LOW break signal is sent after a 2-bit wait upon receipt of the last echo.
    hmon->break_length_us = (uint32_t)(bit_time_us * 10);
    hmon->break_wait_us = (uint32_t)(bit_time_us * 2);

    // Echo timeout duration is 12 bit times (start bit + 8 data bits + stop bit + 1 bit time)
    hmon->echo_timeout_duration_us = (uint32_t)(bit_time_us * 12);

    // Rx timeout duration is: 23 bit times
    // - Cancel command delay: 11 bit times
    // - Data return delay: 2 bit times
    // - Data length: 10 bit times
    hmon->rx_timeout_duration_us = (uint32_t)(bit_time_us * 23);

    // Update monitor baud rate state
    hmon->state_mon08Baudrate = target_baud;

    return 1;
}

/**
 * @brief  If current power state is MON08_POWER_ON, executes the MON08 entry sequence via Power-On Reset (POR).
 * @note   Standard Reset pin is insufficient for security byte bypass; a full POR is required to force the MCU to re-evaluate
 *         the security bytes upon Monitor Mode entry.
 * @param  hmon Mon08 configuration and status structure
 */
void mon08_reset(Mon08_HandleTypeDef *hmon) {
    if (hmon == NULL || hmon->Init == NULL) return;

    //
    if (hmon->state_power != MON08_POWER_ON) return;
    
    // Stop external clock generation to ensure a clean start
    HAL_TIM_PWM_Stop(hmon->Init->htim_clock, hmon->Init->ch_clock);

    // Disable MCU Power, shorting Vcc pin to GND to avoid parasitic capacitance that could mantain the Vcc line over 0.1V
    mon08_setPower(hmon, MON08_POWER_OFF);
    DWT_DelayUs(2000); // 10 ms discharge
    mon08_setPower(hmon, MON08_POWER_ON);
    DWT_DelayUs(200); // 200 us stabilization

    // Enable the external clock
    __disable_irq();
    HAL_TIM_PWM_Start(hmon->Init->htim_clock, hmon->Init->ch_clock);
    //mon08_setClock(hmon, hmon->Init->target_clock_frequency);
    DWT_DelayUs(hmon->state_cgmxclkT_us);
    __enable_irq();

    // Now, the MCU is synchronized and waiting for the  8 security bytes on the PTA0 line.
}

/**
 * @brief       Reset status (hmon->status_tx) of the last transaction to MON08_STATUS_IDLE.
 * @param hmon  Mon08 configuration and status structure
 */
void mon08_beginSend(Mon08_HandleTypeDef *hmon)
{
    if (hmon == NULL || hmon->Init == NULL) return;
    hmon->status_tx = MON08_STATUS_IDLE;
}

/**
 * @brief  Sends a single byte to the HC08 and wait for next send and optionally reads the echo/response. 
 * @note   Transaction Guard: The function executes only if the current 'status'
 *         is IDLE or OK. If a previous call in a sequence failed,
 *         subsequent calls are skipped to prevent undefined behavior. Call mon08_beginSend() to reset the status to idle.
 * @param  hmon         Mon08 configuration and status structure
 * @param  data         Byte to be transmitted.
 * @param  readResponse If equals to 1, returns the response byte (or 0x00 if no response is detected).
 * @return              The byte received from the HC08 (if readResponse is 1), otherwise returns the echoed byte.
 */
uint8_t mon08_send(Mon08_HandleTypeDef *hmon, uint8_t data, uint8_t readResponse) {
    uint8_t rx = mon08_sendIT(hmon, data, readResponse);
    DWT_DelayUs(hmon->bit_duration_us);
    return rx;
}

/**
 * @brief  Sends a single byte to the HC08 without waiting delay for next send and optionally reads the echo/response. 
 * @note   Transaction Guard: The function executes only if the current 'status'
 *         is IDLE or OK. If a previous call in a sequence failed,
 *         subsequent calls are skipped to prevent undefined behavior. Call mon08_beginSend() to reset the status to idle.
 * @param  hmon         Mon08 configuration and status structure
 * @param  data         Byte to be transmitted.
 * @param  readResponse If equals to 1, returns the response byte (or 0x00 if no response is detected).
 * @return              The byte received from the HC08 (if readResponse is 1), otherwise returns the echoed byte.
 */
uint8_t mon08_sendIT(Mon08_HandleTypeDef *hmon, uint8_t data, uint8_t readResponse){
    if (hmon == NULL || hmon->Init == NULL) return 0;

    // Copy address in struct to avoid multiple indirection
    MON08_STATUS *status = &hmon->status_tx;
    UART_HandleTypeDef *huart_mon = hmon->Init->huart_mon;
    USART_TypeDef *huart_mon_instance = huart_mon->Instance;
    uint8_t rx_byte = 0;   

    // Status Guard: Check for previous errors in the transaction chain
    if (*status != MON08_STATUS_IDLE && *status != MON08_STATUS_OK) return 0x00;

    _mon08_sendByte(huart_mon_instance, data);

    // Read echo response
    if (!_mon08_receiveByte(huart_mon_instance, &rx_byte, TOLERANCE(hmon->echo_timeout_duration_us))) {
        *status = MON08_STATUS_NO_ECHO;
        return 0x00;
    }

    // Validate echo response
    if (rx_byte != data) {
        *status = MON08_STATUS_BAD_ECHO;
        return rx_byte;
    }

    // If we don't need to read the response, the transmission can be considered successful, otherwise wait for the response
    if (readResponse) {
        if (!_mon08_receiveByte(huart_mon_instance, &rx_byte, TOLERANCE(hmon->rx_timeout_duration_us))) {
            *status = MON08_STATUS_NO_RESPONSE;
            return 0x00;
        }
    }

    *status = MON08_STATUS_OK;
    return rx_byte;
}

/**
 * @brief       Authenticate the target. Check hmon->auth_status for authentication result.
 * @details     This function will perform the following steps:
 *              1. Trigger POR circuit
 *              2. Send eight security bytes (each send will be followed by an echo)
 *              3. Check the break signal
 *              4. Check reset vector (0xFFFE). It must be different from 0xAD (return value when unauthorized)
 * @note                    This require the target to be in the MON08_POWER_ON state, otherwise the reset will not be performed.
 * @param hmon              Mon08 configuration and status structure
 * @param security_bytes    Authentication security bytes (0xFFF6-0xFFFD)
 * @return                  Authentication result:
*                           0 - the authentication process failed.
*                           1 - the authentication was successful. 
*                           2 - the authentication process was successful but the target is still locked.
*/
uint8_t mon08_auth(Mon08_HandleTypeDef *hmon, uint8_t security_bytes[8]){

    if (hmon == NULL || hmon->Init == NULL) return 0;
    
    // Reset the target
    mon08_reset(hmon);

    // Send the eight security bytes
    mon08_beginSend(hmon);
    for (int i = 0; i < 7; i++) {
        mon08_send(hmon, security_bytes[i], 0);
    }

    // Last send don't need to wait 1 bit time, because we want to listen immediately for the break response
    mon08_sendIT(hmon, security_bytes[7], 0);

    if (hmon->status_tx != MON08_STATUS_OK) {
        // In this case, reading the hmon->status_tx can tell the reason of the failure
        hmon->auth_status = MON08_AUTH_COM_FAILED;
        return 0;
    }

    // Check the break signal
    uint32_t breakLen = DWT_pulseIn(hmon->Init->gpioPort_huart_mon, 
                                    hmon->Init->gpioPin_huart_mon, 
                                    GPIO_PIN_RESET, 
                                    TOLERANCE(hmon->break_wait_us),
                                    TOLERANCE(hmon->break_length_us));
    
    if (breakLen == 0) {
        hmon->auth_status = MON08_AUTH_NO_BREAK;
        return 0;
    }
    else if (breakLen == UINT32_MAX) {
        hmon->auth_status = MON08_AUTH_BREAK_TIMEOUT;
        return 0;
    }
    else if (breakLen < NEG_TOLERANCE(hmon->break_length_us)) {
        hmon->auth_status = MON08_AUTH_INVALID_BREAK;
        return 0;
    }

    // Read the reset vector
    uint8_t rx_byte = 0x00;
    DWT_DelayUs(hmon->bit_duration_us);
    if (!mon08_cmdRead(hmon, &rx_byte, 0xFFFE)){
        hmon->auth_status = MON08_AUTH_INVALID_RESPONSE;
        return 0;
    }

    if (rx_byte == 0xAD){
        hmon->auth_status = MON08_AUTH_UNAUTHORIZED;
        return 2;
    }
    else {
        hmon->auth_status = MON08_AUTH_OK;
        return 1;
    }
}

/**
 * @brief           Read byte from target memory 
 * @param hmon      Mon08 configuration and status structure
 * @param data      Pointer to store the contents of specified address
 * @param addr      Address to read
 * @return          1 if the command was successful, 0 if the command failed (check hmon->status_tx for error reason)
 */
uint8_t mon08_cmdRead(Mon08_HandleTypeDef *hmon, uint8_t *data, uint16_t addr) {
    mon08_beginSend(hmon);
    mon08_send(hmon, MON08_CMD_READ, 0);                    // Send the read command
    mon08_send(hmon, (uint8_t)(addr >> 8), 0);              // Send the high byte of the address
    uint8_t rx_byte = mon08_send(hmon, (uint8_t)addr, 1);   // Send the low byte of the address and get the response
    
    // Check for transmission status
    if (hmon->status_tx != MON08_STATUS_OK) return 0;

    *data = rx_byte;
    return 1;
}

/**
 * @brief           Write byte to memory
 * @param hmon      Mon08 configuration and status structure
 * @param addr      Address to write
 * @param data      Byte to write
 * @return          1 if the command was successful, 0 if the command failed (check hmon->status_tx for error reason)
 */
uint8_t mon08_cmdWrite(Mon08_HandleTypeDef *hmon, uint16_t addr, uint8_t data){
    mon08_beginSend(hmon);
    mon08_send(hmon, MON08_CMD_WRITE, 0);           // Send the write command
    mon08_send(hmon, (uint8_t) (addr >> 8), 0);     // Send the high byte of the address
    mon08_send(hmon, (uint8_t) addr, 0);            // Send the low byte of the address
    mon08_send(hmon, data, 0);                      // Send the data to be written

    if (hmon->status_tx != MON08_STATUS_OK) return 0;
    return 1;
}

/**
 * @brief           Read next 2 bytes in memory from last address accessed
 * @param hmon      Mon08 configuration and status structure
 * @param data_1    Pointer to store the content of the first byte
 * @param data_2    Pointer to store the content of the second byte
 * @return          1 if the command was successful, 0 if the command failed (check hmon->status_tx for error reason)
 */
uint8_t mon08_cmdIRead(Mon08_HandleTypeDef *hmon, uint8_t *data_1, uint8_t *data_2){
    mon08_beginSend(hmon);

    uint8_t rx_1 = 0x00;
    uint8_t rx_2 = 0x00;

    rx_1 = mon08_sendIT(hmon, MON08_CMD_IREAD, 1);

    // Read the second byte
    if (!_mon08_receiveByte(hmon->Init->huart_mon->Instance, &rx_2, TOLERANCE(hmon->rx_timeout_duration_us))) {
        hmon->status_tx = MON08_STATUS_NO_RESPONSE;
    }
    
    if (hmon->status_tx != MON08_STATUS_OK) return 0;
    *data_1 = rx_1;
    *data_2 = rx_2;

    // Assure that the next command is after 1 bit duration
    DWT_DelayUs(hmon->bit_duration_us);
    
    return 1;
}

/**
 * @brief           Write to last address accessed + 1
 * @param hmon      Mon08 configuration and status structure
 * @param data      Byte to write
*  @return          1 if the command was successful, 0 if the command failed (check hmon->status_tx for error reason)
 */
uint8_t mon08_cmdIWrite(Mon08_HandleTypeDef *hmon, uint8_t data){
    mon08_beginSend(hmon);
    mon08_send(hmon, MON08_CMD_IWRITE, 0);
    mon08_send(hmon, data, 0);
    if (hmon->status_tx != MON08_STATUS_OK) return 0;
    return 1;
}

/**
 * @brief           Executes PULH and RTI instructions
 * @param hmon      Mon08 configuration and status structure
 * @return          1 if the command was successful, 0 if the command failed (check hmon->status_tx for error reason)
 */
uint8_t mon08_cmdRun(Mon08_HandleTypeDef *hmon){
    mon08_beginSend(hmon);
    mon08_send(hmon, MON08_CMD_RUN, 0);
    if (hmon->status_tx != MON08_STATUS_OK) return 0;
    return 1;
}

/**
 * @brief Set the push-pull power control transistors
 * @param hmon Programmer configuration handles.
 * @param power The power state to set. MON08_POWER_OFF: MCU Vcc is shorted to ground, MON08_POWER_ON: MCU Vcc is connected to Vdd, MON08_POWER_TRISTATE: MCU Vcc is floating.
 */
void mon08_setPower(Mon08_HandleTypeDef *hmon, MON08_POWER power)
{
    if (hmon == NULL || hmon->Init == NULL) return;
    
    if (power == MON08_POWER_OFF){
        HAL_GPIO_WritePin(hmon->Init->gpioPort_power_p, hmon->Init->gpioPin_power_p, GPIO_PIN_SET);
        DWT_DelayUs(250);
        HAL_GPIO_WritePin(hmon->Init->gpioPort_power_n, hmon->Init->gpioPin_power_n, GPIO_PIN_SET);
        DWT_DelayUs(250);
        hmon->auth_status = MON08_AUTH_UNKNOWN;
        hmon->state_power = power;
    }
    else if (power == MON08_POWER_ON){
        HAL_GPIO_WritePin(hmon->Init->gpioPort_power_n, hmon->Init->gpioPin_power_n, GPIO_PIN_RESET);
        DWT_DelayUs(250);
        HAL_GPIO_WritePin(hmon->Init->gpioPort_power_p, hmon->Init->gpioPin_power_p, GPIO_PIN_RESET);
        DWT_DelayUs(250);
        hmon->auth_status =  hmon->state_power != MON08_POWER_ON ? MON08_AUTH_WAITING_CODE : hmon->auth_status;
        hmon->state_power = power;
    }
    else if (power == MON08_POWER_HIZ){
        HAL_GPIO_WritePin(hmon->Init->gpioPort_power_n, hmon->Init->gpioPin_power_n, GPIO_PIN_RESET);
        DWT_DelayUs(250);
        HAL_GPIO_WritePin(hmon->Init->gpioPort_power_p, hmon->Init->gpioPin_power_p, GPIO_PIN_SET);
        DWT_DelayUs(250);
        hmon->auth_status = MON08_AUTH_UNKNOWN;
        hmon->state_power = power;
    }
}

/**
 * @brief       Set the charge pump state for generating Vtst to be applied on IRQ pin
 * @details     To enter in monitor mode, IRQ pin must be pulled atleast to Vcc+2.5V and not exceeding 8V
 * @note        If the voltage is applied externally, the charge pump must be disabled.
 * @param hmon  Mon08 configuration and status structure
 * @param value Desidered charge pump state (1=enabled/0=disabled).
 */
void mon08_setChargePump(Mon08_HandleTypeDef *hmon, uint8_t value)
{
    if (hmon == NULL || hmon->Init == NULL) return;
    

    if (value){

        // Get the ARR value to calculate 50% duty cycle
        uint32_t current_arr = __HAL_TIM_GET_AUTORELOAD(hmon->Init->htim_chargePump);
        
        // Set PWM to 50% 
        __HAL_TIM_SET_COMPARE(hmon->Init->htim_chargePump, hmon->Init->ch_chargePump, (current_arr + 1) / 2);

        // Start the PWM
        HAL_TIM_PWM_Start(hmon->Init->htim_chargePump, hmon->Init->ch_chargePump);
    }  
    else {
        // Set PWM to 0%
        __HAL_TIM_SET_COMPARE(hmon->Init->htim_chargePump, hmon->Init->ch_chargePump, 0);

        // Generate an update event to apply the new pwm value immediately
        hmon->Init->htim_chargePump->Instance->EGR = TIM_EGR_UG;

        // Stop the PWM. The output pin is now guaranteed to be LOW
        HAL_TIM_PWM_Stop(hmon->Init->htim_chargePump, hmon->Init->ch_chargePump);
    }

    hmon->state_chargePump = value;
}
