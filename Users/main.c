#include "sys.h"
#include "delay.h"
#include "led.h"
#include "battery.h"           //电池ADC采集+TP4056状态
#include "key.h"
#include "oled.h"
#include "uart1.h"
#include "FreeRTOS.h"
#include "freertos_test.h"
#include "task.h"

int main(void)
{
    HAL_Init();                         //初始化HAL库
    stm32_clock_init(RCC_PLL_MUL9);    //系统时钟72MHz
    delay_init();

    led_init();                         //5 路LEDPWM
    battery_init();                     //ADC电池电压采集
    vbus_init();                        //Type-C插入检测
    key_init();                         //KEY1 板载按键
    key2_init();                        //KEY2 板载按键按住查看电量
    oled_init();                        //OLED 显示屏
    uart1_init(115200);                 //调试串口 printf

    oled_fill(0x00);
    printf("battery indicator start\r\n");

    freertos_test();                    //创建业务任务
    vTaskStartScheduler();             //启动FreeRTOS调度器

    while(1);
}
