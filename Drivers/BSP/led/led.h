#ifndef __LED_H__
#define __LED_H__

#include "sys.h"

#define LED_NUM        5u      /* 5 颗电量指示灯 */
#define LED_PWM_MAX    500u    /* PWM 占空比上限, 对应 0~500 映射 */

/* 通道对应引脚:
   ch0 -> PA6  TIM3_CH1
   ch1 -> PA7  TIM3_CH2
   ch2 -> PB0  TIM3_CH3
   ch3 -> PB1  TIM3_CH4
   ch4 -> PA2  TIM2_CH3
*/

void led_init(void);
void led_set_pwm(uint8_t ch, uint16_t pwm);   /* ch:0~4, pwm:0~LED_PWM_MAX */
void led_all_off(void);

#endif
