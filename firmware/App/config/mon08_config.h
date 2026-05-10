#ifndef mon08_config_h
#define mon08_config_h

#include "mon08.h"



extern TIM_HandleTypeDef TIMER_CHARGEPUMP;
extern TIM_HandleTypeDef TIMER_CLOCK;
extern UART_HandleTypeDef UART_MON08;

// Monitor interface configuration, common to all applets
Mon08_Config_t hmon08_config = {
	.htim_clock = &TIMER_CLOCK,
	.htim_chargePump = &TIMER_CHARGEPUMP,
	.ch_clock = TIM_CHANNEL_1,
	.ch_chargePump = TIM_CHANNEL_1,
	.huart_mon = &UART_MON08,
	.gpioPort_huart_mon = UART_MON08_GPIO_Port,
	.gpioPin_huart_mon = UART_MON08_Pin,
	.gpioPort_power_n = POWER_N_GPIO_Port,
	.gpioPort_power_p = POWER_P_GPIO_Port,
	.gpioPin_power_n = POWER_N_Pin,
	.gpioPin_power_p = POWER_P_Pin,
	.htim_clock_APBx_freq = 72000000,

    #ifdef MON08_ENABLE_GLITCHER
	.gpioPort_glitcher = GLITCHER_GPIO_Port,
	.gpioPort_trigger = OSC_TRIGGER_GPIO_Port,
	.gpioPin_glitcher = GLITCHER_Pin,
	.gpioPin_trigger = OSC_TRIGGER_Pin,
    #endif
};

#endif