#include <stdio.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "led.h"
#include "key.h"
#include "battery.h"           //电池ADC采集+电量估算
#include "oled.h"
#include "freertos_test.h"

//系统状态枚举
enum
{
    SYS_OFF = 0,      //关机:所有灯灭
    SYS_ON,           //开机使用:电量PWM映射
    SYS_STDBY,        //待机:所有灯缓慢呼吸
    SYS_FULL,         //充满:5灯常亮
    SYS_CHARGING,     //关机态充电:OLED显示Charge,流水灯
    SYS_CHRG_DISP     //开机态充电:边充边放,OLED显示Charge&Discharge,流水灯
};

//ON态静置多久自动进入呼吸待机:100*200ms=20s;充电中不计时
#define STDBY_TIMEOUT_TICKS  100u

//低电<20%:仅LED1以固定PWM闪烁,其余4颗灭;1000ms亮/1000ms灭
#define LOW_BAT_PWM          125u    //低电LED1固定占空比
#define LOW_BAT_ON_TICKS     20u     //20*50ms=1000ms翻转一次亮灭

typedef struct
{
    uint8_t  sys_state;    //用户开关状态:OFF/ON/STDBY
    uint8_t  disp_state;   //实际显示状态
    uint16_t bat_mv;       //电池电压mV
    uint8_t  soc;          //电量0~100%
    uint8_t  vbus;         //1=检测到Type-C5V(充电器插入),0=未插
    uint8_t  idle_ticks;   //ON态待机计时(200ms节拍),到阈值转待机
    uint8_t  view_remain;  //关机态单击查看电量剩余节拍(200ms单位)
    uint8_t  soc_only;     //1=按住KEY2,OLED只显示电量;松开恢复正常显示
} AppStatus_t;

static AppStatus_t       app = {0};
static SemaphoreHandle_t app_mutex = NULL;
static uint16_t          disp_tick = 0;     //display_task50ms节拍计数

//LED显示模板

//放电模板:5档分段,已满档常亮,当前档段内渐变;电量<20%闪烁
static void render_discharge(uint16_t *pwm)
{
    uint8_t  level = app.soc / 20;
    uint8_t  rem   = app.soc % 20;
    uint8_t  i;
    uint16_t cur;

    //低电<20%:仅LED1以固定PWM125闪烁,其余4颗灭;1000ms亮/1000ms灭
    if(app.soc < 20)
    {
        uint8_t low_on = ((disp_tick / LOW_BAT_ON_TICKS) % 2 == 0);
        pwm[0] = low_on ? LOW_BAT_PWM : 0;
        for(i = 1; i < LED_NUM; i++) pwm[i] = 0;
        return;
    }

    if(level > 5) level = 5;
    for(i = 0; i < LED_NUM; i++)
    {
        if(i < level)        cur = LED_PWM_MAX;
        else if(i == level)  cur = (uint16_t)rem * LED_PWM_MAX / 20;
        else                 cur = 0;
        pwm[i] = cur;
    }
}

//待机模板:5灯统一缓慢呼吸,2s三角波0~400
static void render_standby(uint16_t *pwm)
{
    uint16_t phase = disp_tick % 40;
    uint16_t v;
    uint8_t  i;

    if(phase < 20) v = phase * 20;
    else           v = (40 - phase) * 20;
    for(i = 0; i < LED_NUM; i++) pwm[i] = v;
}

//充满模板:5灯全部常亮
static void render_full(uint16_t *pwm)
{
    uint8_t i;
    for(i = 0; i < LED_NUM; i++) pwm[i] = LED_PWM_MAX;
}

//充电模板:流水灯LED1->LED5依次单颗点亮循环,其余熄灭
#define CHARGE_RAIN_TICKS  10u    //每颗保持10*50ms=500ms后移到下一颗
static void render_charging(uint16_t *pwm)
{
    uint8_t i;
    uint8_t idx = (disp_tick / CHARGE_RAIN_TICKS) % LED_NUM;

    for(i = 0; i < LED_NUM; i++)
        pwm[i] = (i == idx) ? LED_PWM_MAX : 0;
}

//任务1:电池电压采集
static void battery_task(void *arg)
{
    while(1)
    {
        xSemaphoreTake(app_mutex, portMAX_DELAY);
        app.bat_mv = battery_get_mv();
        app.soc    = battery_get_soc(app.bat_mv);
        app.vbus   = vbus_is_online();            //检测Type-C5V是否插入
        if(app.view_remain > 0) app.view_remain--;

        //ON态静置计时:满20s转呼吸待机;插着充电器(vbus=1)边充边放时不计时、不转待机
        if(app.sys_state == SYS_ON && app.vbus == 0)
        {
            if(app.idle_ticks < STDBY_TIMEOUT_TICKS) app.idle_ticks++;
            else                                     app.sys_state = SYS_STDBY;
        }
        xSemaphoreGive(app_mutex);

        vTaskDelay(200);
    }
}

//任务2:按键扫描
static void key_task(void *arg)
{
    uint8_t ev;

    while(1)
    {
        ev = key_scan();
        xSemaphoreTake(app_mutex, portMAX_DELAY);

        //KEY2:按住满200ms置仅电量模式;松开由扫描函数立即清零
        app.soc_only = key2_soc_pressed();

        if(ev != KEY_NONE)
        {
            if(ev == KEY_CLICK)
            {
                //单击仅在关机态临时查看电量;不做使用/待机切换
                if(app.sys_state == SYS_OFF)
                {
                    app.view_remain = 15;              //关机态单击:临时显示电量3s
                }
            }
            else if(ev == KEY_LONG)
            {
                if(app.sys_state == SYS_OFF)
                {
                    app.sys_state  = SYS_ON;           //长按开机
                    app.idle_ticks = 0;                //重置待机计时
                }
                else
                {
                    app.sys_state  = SYS_OFF;          //长按关机
                    app.idle_ticks = 0;
                    app.view_remain = 0;
                }
            }
        }

        xSemaphoreGive(app_mutex);
        vTaskDelay(20);
    }
}

//任务3:LED灯显示刷新
static void display_task(void *arg)
{
    uint16_t pwm[LED_NUM] = {0};
    uint8_t  i;

    while(1)
    {
        xSemaphoreTake(app_mutex, portMAX_DELAY);

        /*判定优先级:满电常亮>PB12检测到5V插入判充电>未插充电器按开关状态
         *充电再细分:OFF态充电=Charge(仅充电);ON/STDBY态充电=Charge&Discharge(边充边放)*/
        if(app.bat_mv >= BAT_FULL_DETECT_MV)
        {
            app.disp_state = SYS_FULL;
        }
        else if(app.vbus)
        {
            if(app.sys_state == SYS_OFF) app.disp_state = SYS_CHARGING;
            else                         app.disp_state = SYS_CHRG_DISP;
        }
        else
        {
            app.disp_state = app.sys_state;
        }

        switch(app.disp_state)
        {
            case SYS_FULL:            render_full(pwm);       break;
            case SYS_CHARGING:
            case SYS_CHRG_DISP:       render_charging(pwm);   break;
            case SYS_STDBY:           render_standby(pwm);    break;
            case SYS_ON:              render_discharge(pwm);  break;
            case SYS_OFF:
            default:
                for(i = 0; i < LED_NUM; i++) pwm[i] = 0;
                break;
        }

        //关机态单击临时查看电量:用放电模板覆盖显示3s
        if(app.sys_state == SYS_OFF && app.view_remain > 0)
            render_discharge(pwm);

        xSemaphoreGive(app_mutex);

        for(i = 0; i < LED_NUM; i++) led_set_pwm(i, pwm[i]);

        disp_tick++;
        vTaskDelay(50);
    }
}

static char last_vbat[20]  = {0};
static char last_soc[20]   = {0};
static char last_state[24]  = {0};

//任务4:OLED刷新
static void oled_task(void *arg)
{
    char        sbuf[20], stbuf[24], blank[17];
    const char *s;
    uint8_t     soc, st, only;
    static uint8_t last_only = 0xFF;   //上次仅电量模式标志,检测模式切换

    while(1)
    {
        xSemaphoreTake(app_mutex, portMAX_DELAY);
        soc   = app.soc;
        st    = app.disp_state;
        only  = app.soc_only;
        xSemaphoreGive(app_mutex);

        //正常/仅电量模式切换:清空三行缓存,切换瞬间整屏按新模式重绘,无残留
        if(only != last_only)
        {
            last_vbat[0]  = 0;
            last_soc[0]   = 0;
            last_state[0] = 0;
            last_only     = only;
        }

        switch(st)
        {
            case SYS_FULL:      s = "FULL";               break;
            case SYS_CHARGING:  s = "Charge";             break;
            case SYS_CHRG_DISP: s = "Charge & Discharge"; break;
            case SYS_ON:        s = "ON";                 break;
            case SYS_STDBY:     s = "STDBY";              break;
            default:            s = "OFF";                break;
        }

        sprintf(sbuf, "SOC:%3d%%", soc);
        sprintf(stbuf, "%-20s", s);   //状态左对齐补空格到20列,短串切换时不残留旧字符
        memset(blank, ' ', 16); blank[16] = 0;   //16个空格,用于擦除整行

        //整段软件I2C刷新期间挂起调度,防止被高优先级任务打断总线时序
        vTaskSuspendAll();

        if(only)
        {
            //仅电量:只保留SOC行,电压行/状态行擦成空格
            if(strcmp(blank, last_vbat) != 0)
            {
                oled_show_string(0, 0, blank, 16);
                strcpy(last_vbat, blank);
            }
            if(strcmp(blank, last_state) != 0)
            {
                oled_show_string(0, 4, blank, 16);
                strcpy(last_state, blank);
            }
            if(strcmp(sbuf, last_soc) != 0)
            {
                oled_show_string(0, 2, sbuf, 16);
                strcpy(last_soc, sbuf);
            }
        }
        else
        {
            //正常态(未按KEY2):只显第三行状态,第一行电压、第二行电量擦成空格
            if(strcmp(blank, last_vbat) != 0)
            {
                oled_show_string(0, 0, blank, 16);
                strcpy(last_vbat, blank);
            }
            if(strcmp(blank, last_soc) != 0)
            {
                oled_show_string(0, 2, blank, 16);
                strcpy(last_soc, blank);
            }
            if(strcmp(stbuf, last_state) != 0)
            {
                oled_show_string(0, 4, stbuf, 12);   //6x12小字,容纳Charge&Discharge
                strcpy(last_state, stbuf);
            }
        }

        xTaskResumeAll();

        vTaskDelay(200);
    }
}

//系统入口:创建互斥量与任务
void freertos_test(void)
{
    app_mutex = xSemaphoreCreateMutex();
    app.sys_state   = SYS_OFF;
    app.disp_state  = SYS_OFF;
    app.bat_mv      = 0;
    app.soc         = 0;
    app.vbus        = 0;
    app.idle_ticks  = 0;
    app.view_remain = 0;
    app.soc_only    = 0;

    xTaskCreate(battery_task,  "batt", 128, NULL, 2, NULL);
    xTaskCreate(key_task,      "key",  128, NULL, 3, NULL);
    xTaskCreate(display_task,  "disp", 128, NULL, 2, NULL);
    xTaskCreate(oled_task,      "oled", 128, NULL, 1, NULL);
}
