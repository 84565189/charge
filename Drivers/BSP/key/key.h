#ifndef __KEY_H__
#define __KEY_H__

#include "sys.h"

/* 按键事件返回值 */
#define KEY_NONE    0u      /* 无事件 */
#define KEY_CLICK   1u      /* 短按(单击): 200ms 内松开 */
#define KEY_LONG    2u      /* 长按: 按住超过阈值 */

/* KEY1 板载按键: PA0-WKUP, 内部上拉, 按下为低电平 */
void    key_init(void);
uint8_t key_scan(void);     /* 20ms 周期调用, 返回 KEY_xxx 事件 */

/* KEY2 板载按键(SW2): PA1, 内部上拉, 按下为低电平; 若实际换脚只改下面两个宏 */
#define KEY2_PORT       GPIOA
#define KEY2_PIN        GPIO_PIN_1

void    key2_init(void);
/* 20ms 周期调用: 返回 1=已按住满 200ms(仅显示电量); 0=未进入或已松开 */
uint8_t key2_soc_pressed(void);

#endif
