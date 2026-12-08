#ifndef __BATTERY_H__
#define __BATTERY_H__

#include "sys.h"

/* 分压电阻(kΩ): R1 接电池->ADC节点, R2 接 ADC节点->GND
 * Vadc = Vbat * R2/(R1+R2),  Vbat = Vadc * (R1+R2)/R2
 * 示例: R1=10k, R2=22k, 4.2V 分压后约 2.89V, 落在 3.3V ADC 范围内
 */
#define BAT_R1              100u
#define BAT_R2              100u
#define BAT_VREF_MV         3300u     /* ADC 参考电压 mV */
#define ADC_MAX             4095u      /* 12 位 ADC 满量程 */

#define BAT_EMPTY_MV        3000u     /* 放空电压 3.0V -> SOC 0% */
#define BAT_FULL_MV         4200u     /* 满电电压 4.2V -> SOC 100% */
#define BAT_FULL_DETECT_MV  4150u     /* 纯电压判满阈值: >=4.15V 视为充满 */

/* ===== Type-C VBUS 5V 插入检测 =====
 * 5V 经 100k+100k 分压 -> 2.5V 接 PB12; 读到高电平=充电器已插入 */
#define VBUS_PORT        GPIOB
#define VBUS_PIN         GPIO_PIN_12

void     battery_init(void);
uint16_t battery_get_mv(void);          /* 返回电池电压 mV */
uint8_t  battery_get_soc(uint16_t mv);  /* 电压 mV -> 0~100% */
void     vbus_init(void);               /* VBUS 检测引脚初始化 */
uint8_t  vbus_is_online(void);          /* 1=检测到 5V(充电中), 0=未插充电器 */

#endif
