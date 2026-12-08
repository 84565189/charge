#include "battery.h"

ADC_HandleTypeDef bat_adc = {0};

static uint16_t adc_read_once(uint32_t ch)
{
    ADC_ChannelConfTypeDef cfg = {0};

    cfg.Channel    = ch;
    cfg.Rank       = ADC_REGULAR_RANK_1;
    cfg.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
    HAL_ADC_ConfigChannel(&bat_adc, &cfg);

    HAL_ADC_Start(&bat_adc);
    HAL_ADC_PollForConversion(&bat_adc, 10);
    return (uint16_t)HAL_ADC_GetValue(&bat_adc);
}

void battery_init(void)
{
    bat_adc.Instance = ADC1;
    bat_adc.Init.ScanConvMode = ADC_SCAN_DISABLE;
    bat_adc.Init.ContinuousConvMode = DISABLE;
    bat_adc.Init.NbrOfConversion = 1;
    bat_adc.Init.DiscontinuousConvMode = DISABLE;
    bat_adc.Init.NbrOfDiscConversion = 0;
    bat_adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    bat_adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    HAL_ADC_Init(&bat_adc);
    HAL_ADCEx_Calibration_Start(&bat_adc);
}

//ADC 底层引脚初始化回调: HAL_ADC_Init 内部自动调用
void HAL_ADC_MspInit(ADC_HandleTypeDef *hadc)
{
    if(hadc->Instance == ADC1)
    {
        RCC_PeriphCLKInitTypeDef clk = {0};
        GPIO_InitTypeDef gpio = {0};

        __HAL_RCC_ADC1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        gpio.Pin  = GPIO_PIN_4;                 //PA4 = ADC1_IN4
        gpio.Mode = GPIO_MODE_ANALOG;
        HAL_GPIO_Init(GPIOA, &gpio);

        clk.PeriphClockSelection = RCC_PERIPHCLK_ADC;
        clk.AdcClockSelection = RCC_ADCPCLK2_DIV6;
        HAL_RCCEx_PeriphCLKConfig(&clk);
    }
}

uint16_t battery_get_mv(void)
{
    uint32_t sum = 0;
    uint8_t  i;
    uint16_t adc;
    uint32_t vadc_mv, vbat_mv;

    for(i = 0; i < 8; i++) sum += adc_read_once(ADC_CHANNEL_4);
    adc = (uint16_t)(sum / 8);                          //8 次平均降噪

    vadc_mv = (uint32_t)adc * BAT_VREF_MV / ADC_MAX;   //ADC 节点电压 mV
    vbat_mv = vadc_mv * (BAT_R1 + BAT_R2) / BAT_R2;    //反算电池电压 mV

    return (uint16_t)vbat_mv;
}

uint8_t battery_get_soc(uint16_t mv)
{
    int32_t soc;

    if(mv <= BAT_EMPTY_MV) return 0;
    if(mv >= BAT_FULL_MV)  return 100;

    soc = (int32_t)(mv - BAT_EMPTY_MV) * 100 / (BAT_FULL_MV - BAT_EMPTY_MV);
    return (uint8_t)soc;
}

//===== Type-C VBUS 5V 插入检测 =====
#define VBUS_DEBOUNCE   2u        //连续 2 次一致(200ms*2=400ms)才判定稳定

static uint8_t vbus_last_raw  = 0;     //上一次原始电平: 1=高(有5V)
static uint8_t vbus_stable    = 0;     //消抖后稳定结果
static uint8_t vbus_debounce  = 0;     //一致计数

//VBUS 检测引脚初始化: 下拉输入, 分压下地, 悬空不会误判高
void vbus_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOB_CLK_ENABLE();
    gpio.Mode  = GPIO_MODE_INPUT;
    gpio.Pull  = GPIO_PULLDOWN;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    gpio.Pin   = VBUS_PIN;
    HAL_GPIO_Init(GPIOB, &gpio);
}

//周期调用(200ms): 电平连续一致才更新稳定结果, 滤除插拔抖动
uint8_t vbus_is_online(void)
{
    uint8_t raw = (HAL_GPIO_ReadPin(VBUS_PORT, VBUS_PIN) == GPIO_PIN_SET) ? 1u : 0u;

    if(raw == vbus_last_raw)
    {
        if(vbus_debounce < VBUS_DEBOUNCE) vbus_debounce++;
    }
    else
    {
        vbus_last_raw = raw;
        vbus_debounce = 0;
    }

    if(vbus_debounce >= VBUS_DEBOUNCE) vbus_stable = raw;
    return vbus_stable;
}
