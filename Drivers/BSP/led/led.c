#include "led.h"

TIM_HandleTypeDef tim3_handle = {0};   //TIM3: CH1~CH4 -> PA6/PA7/PB0/PB1
TIM_HandleTypeDef tim2_handle = {0};   //TIM2: CH3      -> PA2

//定时器PWM底层初始化回调:HAL_TIM_PWM_Init 内部自动调用
void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef *htim)
{
    GPIO_InitTypeDef gpio = {0};

    gpio.Mode  = GPIO_MODE_AF_PP;        //复用推挽输出
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;

    if(htim->Instance == TIM3)
    {
        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_GPIOB_CLK_ENABLE();
        __HAL_RCC_TIM3_CLK_ENABLE();

        gpio.Pin = GPIO_PIN_6 | GPIO_PIN_7;          //PA6=CH1, PA7=CH2
        HAL_GPIO_Init(GPIOA, &gpio);
        gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1;          //PB0=CH3, PB1=CH4
        HAL_GPIO_Init(GPIOB, &gpio);
    }
    else if(htim->Instance == TIM2)
    {
        __HAL_RCC_GPIOA_CLK_ENABLE();
        __HAL_RCC_TIM2_CLK_ENABLE();

        gpio.Pin = GPIO_PIN_2;                        //PA2=TIM2_CH3
        HAL_GPIO_Init(GPIOA, &gpio);
    }
}

//初始化一路定时器的 4/1 路 PWM, ARR=500-1, PSC=72-1 -> 2kHz
static void tim_pwm_base_init(TIM_HandleTypeDef *htim, TIM_TypeDef *instance)
{
    TIM_OC_InitTypeDef oc = {0};

    htim->Instance = instance;
    htim->Init.Prescaler         = 72 - 1;
    htim->Init.Period            = LED_PWM_MAX - 1;
    htim->Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim->Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_PWM_Init(htim);

    oc.OCMode     = TIM_OCMODE_PWM1;
    oc.Pulse      = 0;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;

    if(instance == TIM3)
    {
        HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_1);
        HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_2);
        HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_3);
        HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_4);
        HAL_TIM_PWM_Start(htim, TIM_CHANNEL_1);
        HAL_TIM_PWM_Start(htim, TIM_CHANNEL_2);
        HAL_TIM_PWM_Start(htim, TIM_CHANNEL_3);
        HAL_TIM_PWM_Start(htim, TIM_CHANNEL_4);
    }
    else
    {
        HAL_TIM_PWM_ConfigChannel(htim, &oc, TIM_CHANNEL_3);
        HAL_TIM_PWM_Start(htim, TIM_CHANNEL_3);
    }
}

void led_init(void)
{
    tim_pwm_base_init(&tim3_handle, TIM3);
    tim_pwm_base_init(&tim2_handle, TIM2);
    led_all_off();
}

//设置某一路 LED 占空比, pwm 范围 0~LED_PWM_MAX
void led_set_pwm(uint8_t ch, uint16_t pwm)
{
    if(ch >= LED_NUM) return;
    if(pwm > LED_PWM_MAX) pwm = LED_PWM_MAX;

    switch(ch)
    {
        case 0: __HAL_TIM_SET_COMPARE(&tim3_handle, TIM_CHANNEL_1, pwm); break;
        case 1: __HAL_TIM_SET_COMPARE(&tim3_handle, TIM_CHANNEL_2, pwm); break;
        case 2: __HAL_TIM_SET_COMPARE(&tim3_handle, TIM_CHANNEL_3, pwm); break;
        case 3: __HAL_TIM_SET_COMPARE(&tim3_handle, TIM_CHANNEL_4, pwm); break;
        case 4: __HAL_TIM_SET_COMPARE(&tim2_handle, TIM_CHANNEL_3, pwm); break;
        default: break;
    }
}

void led_all_off(void)
{
    uint8_t i;
    for(i = 0; i < LED_NUM; i++)
        led_set_pwm(i, 0);
}
