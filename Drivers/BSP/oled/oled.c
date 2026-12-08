#include "oled.h"
#include "delay.h"
#include "font.h"

//���� I2C λ����ʱ: 72MHz �±�֤ SCL �������� OLED ����Ҫ��, ��ֹ��λ����
#define I2C_BIT_DELAY()   delay_us(2)

void oled_gpio_init(void)
{
    GPIO_InitTypeDef gpio_initstruct;

    OLED_I2C_SCL_CLK();
    OLED_I2C_SDA_CLK();

    gpio_initstruct.Pin = OLED_I2C_SCL_PIN;
    gpio_initstruct.Mode = GPIO_MODE_OUTPUT_PP;
    gpio_initstruct.Pull = GPIO_PULLUP;
    gpio_initstruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(OLED_I2C_SCL_PORT, &gpio_initstruct);

    gpio_initstruct.Pin = OLED_I2C_SDA_PIN;
    HAL_GPIO_Init(OLED_I2C_SDA_PORT, &gpio_initstruct);
}

void oled_i2c_start(void)
{
    OLED_SCL_SET();
    OLED_SDA_SET();
    I2C_BIT_DELAY();
    OLED_SDA_RESET();
    I2C_BIT_DELAY();
    OLED_SCL_RESET();
    I2C_BIT_DELAY();
}

void oled_i2c_stop(void)
{
    OLED_SCL_SET();
    I2C_BIT_DELAY();
    OLED_SDA_RESET();
    I2C_BIT_DELAY();
    OLED_SDA_SET();
    I2C_BIT_DELAY();
}

void oled_i2c_ack(void)
{
    OLED_SCL_SET();
    I2C_BIT_DELAY();
    OLED_SCL_RESET();
    I2C_BIT_DELAY();
}

void oled_i2c_write_byte(uint8_t data)
{
    uint8_t i, tmp;
    tmp = data;

    for(i = 0; i < 8; i++)
    {
        if((tmp & 0x80) == 0x80)
            OLED_SDA_SET();
        else
            OLED_SDA_RESET();
        tmp = tmp << 1;
        I2C_BIT_DELAY();
        OLED_SCL_SET();
        I2C_BIT_DELAY();
        OLED_SCL_RESET();
        I2C_BIT_DELAY();
    }
}

void oled_write_cmd(uint8_t cmd)
{
    oled_i2c_start();
    oled_i2c_write_byte(0x78);
    oled_i2c_ack();
    oled_i2c_write_byte(0x00);
    oled_i2c_ack();
    oled_i2c_write_byte(cmd);
    oled_i2c_ack();
    oled_i2c_stop();
}

void oled_write_data(uint8_t data)
{
    oled_i2c_start();
    oled_i2c_write_byte(0x78);
    oled_i2c_ack();
    oled_i2c_write_byte(0x40);
    oled_i2c_ack();
    oled_i2c_write_byte(data);
    oled_i2c_ack();
    oled_i2c_stop();
}

void oled_init(void)
{
    oled_gpio_init();

    delay_ms(100);

    oled_write_cmd(0xAE);    //?    / ?? 0xAE ?? 0xAF

    oled_write_cmd(0xD5);    //?? ? ?  /    ?
    oled_write_cmd(0x80);    //0x00~0xFF

    oled_write_cmd(0xA8);    //? ��
    oled_write_cmd(0x3F);    //0x0E~0x3F

    oled_write_cmd(0xD3);    //??
    oled_write_cmd(0x00);    //0x00~0x7F

    oled_write_cmd(0x40);    //?  ? �� 0x40~0x7F

    oled_write_cmd(0xA1);    //?   0xA1      0xA0   ?

    oled_write_cmd(0xC8);    //��   0xC8      0xC0   ��

    oled_write_cmd(0xDA);    //COM    ?
    oled_write_cmd(0x12);

    oled_write_cmd(0x81);    //???
    oled_write_cmd(0xCF);    //0x00~0xFF

    oled_write_cmd(0xD9);    //?
    oled_write_cmd(0xF1);

    oled_write_cmd(0xDB);    //VCOMH?  ? ??
    oled_write_cmd(0x30);

    oled_write_cmd(0xA4);    //?  / ?

    oled_write_cmd(0xA6);    ///  ?  ?  0xA6      0xA7  ?

    oled_write_cmd(0x8D);    //��
    oled_write_cmd(0x14);

    oled_write_cmd(0xAF);    //?
}

void oled_set_cursor(uint8_t x, uint8_t y)
{
    oled_write_cmd(0xB0 + y);
    oled_write_cmd((x & 0x0F) | 0x00);
    oled_write_cmd(((x & 0xF0) >> 4) | 0x10);
}

void oled_fill(uint8_t data)
{
    uint8_t i, j;
    for(i = 0; i < 8; i++)
    {
        oled_set_cursor(0, i);
        for(j = 0; j < 128; j++)
            oled_write_data(data);
    }
}

void oled_show_char(uint8_t x, uint8_t y, uint8_t num, uint8_t size)
{
    uint8_t i, j, page;

    num = num - ' ';
    page = size / 8;
    if(size % 8)
        page++;

    for(j = 0; j < page; j++)
    {
        oled_set_cursor(x, y + j);
        for(i = size / 2 * j; i < size /2 * (j + 1); i++)
        {
            if(size == 12)
                oled_write_data(ascii_6X12[num][i]);
            else if(size == 16)
                oled_write_data(ascii_8X16[num][i]);
            else if(size == 24)
                oled_write_data(ascii_12X24[num][i]);

        }
    }
}

void oled_show_string(uint8_t x, uint8_t y, char *p, uint8_t size)
{
    while(*p != '\0')
    {
        oled_show_char(x, y, *p, size);
        x += size/2;
        p++;
    }
}

void oled_show_chinese(uint8_t x, uint8_t y, uint8_t N)
{
    uint16_t i, j;
    for(j = 0; j < 2; j++)
    {
        oled_set_cursor(x, y + j);
        for(i = 16 *j; i < 16 * (j + 1); i++)
            oled_write_data(lamp_16x16[N][i]);
    }
}

void oled_show_init(void)
{
    oled_fill(0x00);    //

    oled_show_chinese(10,0,1);   //??
    oled_show_chinese(25,0,2);
    oled_show_chinese(40,0,0);

    oled_show_chinese(10,2,12);   //?
    oled_show_chinese(25,2,13);
    oled_show_chinese(40,2,0);

    oled_show_chinese(25,4,11);   //cm
    oled_show_string(96,4,"cm",16);

    oled_show_chinese(10,6,18);   //?
    oled_show_chinese(25,6,19);
    oled_show_chinese(40,6,0);
    oled_show_char(100,6,'s',16);
}

void oled_show_image(uint8_t x, uint8_t y, uint8_t width, uint8_t height, uint8_t *bmp)
{
    uint8_t i, j;
    for(j = 0; j < height; j++)
    {
        oled_set_cursor(x, y + j);
        for(i = 0; i < width; i++)
            oled_write_data(bmp[width * j + i]);
    }
}
