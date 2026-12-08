#include "key.h"

#define KEY_PORT        GPIOA
#define KEY_PIN         GPIO_PIN_0
#define KEY_SCAN_MS     20u        //扫描周期, 与 key_task 周期一致
#define KEY_DEBOUNCE    2u         //2*20ms=40ms 消抖计数
#define KEY_LONG_MS     1500u       //长按阈值 1.5s

static uint8_t  key_stable = 1;    //1=松开(上拉默认高电平)
static uint8_t  debounce   = 0;
static uint16_t hold_ms    = 0;
static uint8_t  long_fired = 0;

void key_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Mode  = GPIO_MODE_INPUT;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    gpio.Pin   = KEY_PIN;
    HAL_GPIO_Init(KEY_PORT, &gpio);
}

//状态机扫描: 不阻塞、不延时, 每次调用返回一次按键事件
uint8_t key_scan(void)
{
    uint8_t level = HAL_GPIO_ReadPin(KEY_PORT, KEY_PIN);  //0=按下
    uint8_t event = KEY_NONE;

    if(level == GPIO_PIN_RESET)                            //读到低电平
    {
        if(debounce < KEY_DEBOUNCE)
        {
            debounce++;                                    //消抖计数未满
        }
        else if(!key_stable)
        {
            //已确认按住, 累计按住时间
            if(hold_ms < 0xFFFF) hold_ms += KEY_SCAN_MS;
            if(hold_ms >= KEY_LONG_MS && !long_fired)
            {
                long_fired = 1;
                event = KEY_LONG;
            }
        }
        else
        {
            //消抖完成, 确认按下沿
            key_stable = 0;
            hold_ms    = 0;
            long_fired = 0;
        }
    }
    else
    {
        debounce = 0;
        if(!key_stable)
        {
            //松开沿: 之前未触发长按 -> 判定为单击
            if(!long_fired) event = KEY_CLICK;
            key_stable = 1;
            hold_ms    = 0;
            long_fired = 0;
        }
    }
    return event;
}

//==================== KEY2: 按住查看电量 ====================
#define KEY2_SCAN_MS    20u        //扫描周期, 与 key_task 周期一致
#define KEY2_DEBOUNCE   2u         //2*20ms=40ms 消抖计数
#define KEY2_HOLD_MS    200u       //按住满 200ms 才进入仅电量显示

static uint8_t  k2_stable  = 1;   //1=松开(上拉默认高电平)
static uint8_t  k2_debounce = 0;
static uint16_t k2_hold_ms  = 0;
static uint8_t  k2_active  = 0;

void key2_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Mode  = GPIO_MODE_INPUT;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    gpio.Pin   = KEY2_PIN;
    HAL_GPIO_Init(KEY2_PORT, &gpio);
}

//非阻塞扫描: 按住满 200ms 置 active; 一旦松开立即清零退出
uint8_t key2_soc_pressed(void)
{
    uint8_t level = HAL_GPIO_ReadPin(KEY2_PORT, KEY2_PIN);  //0=按下

    if(level == GPIO_PIN_RESET)
    {
        if(k2_debounce < KEY2_DEBOUNCE)
        {
            k2_debounce++;                                  //消抖未满
        }
        else if(!k2_stable)
        {
            if(k2_hold_ms < 0xFFFF) k2_hold_ms += KEY2_SCAN_MS;
            if(k2_hold_ms >= KEY2_HOLD_MS) k2_active = 1;   //满 200ms 进入仅电量
        }
        else
        {
            k2_stable  = 0;                                 //消抖完成, 确认按下沿
            k2_hold_ms = 0;
        }
    }
    else
    {
        k2_debounce = 0;
        k2_stable   = 1;
        k2_hold_ms  = 0;
        k2_active   = 0;                                   //松开立即退出仅电量模式
    }
    return k2_active;
}
