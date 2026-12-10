/**
  ******************************************************************************
  * @file    panel_st7701.c
  * @brief   P050FWB01-IPS-CTP(480x854, ST7701S)面板初始化
  * @note    SPI时序与初始化表完全对应ESP32参考例程:
  *          ESP32-LCD/IDF/P050FWB01-IPS-CTP/main/Src/lcd.c (lcd_init_cmds[])
  *          以及 esp_lcd_panel_io_3wire_spi / esp_lcd_st7701 两个组件的时序.
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/*---------------------------------------------------------------------------*/
/* 3线SPI(9bit)软件时序说明:                                                 */
/*   SCL空闲为低, SDA在SCL为低时变化, 上升沿被面板采样(SPI mode0);           */
/*   每个字节先发送1bit DC位: 命令=0, 数据=1, 然后发送8bit数据(MSB first);  */
/*   每个字节单独产生一次CS有效脉冲(与参考实现相同).                         */
/*   对应配置: spi_mode=0, use_dc_bit=1, dc_zero_on_data=0, lsb_first=0.     */
/*---------------------------------------------------------------------------*/

/* Private types -------------------------------------------------------------*/
typedef struct
{
  uint8_t         cmd;        /* 命令 */
  uint8_t         len;        /* 参数个数 */
  const uint8_t  *data;       /* 参数 */
  uint16_t        delay_ms;   /* 发送后延时(ms) */
} panel_init_cmd_t;

/* Private function prototypes -----------------------------------------------*/
static void st7701_spi_delay(void);
static void st7701_spi_byte(uint8_t dc, uint8_t data);
static void st7701_spi_cmd(uint8_t cmd, const uint8_t *data, uint8_t len);

/*---------------------------------------------------------------------------*/
/* 发送初始化表之前的固定命令(与esp_lcd_st7701驱动 panel_st7701_send_init_cmds */
/* 一致): 先关闭Command2(BKxSEL), 再设置MADCTL和COLMOD.                       */
/*---------------------------------------------------------------------------*/
static const uint8_t st7701_bkxsel_dis[5] = {0x77, 0x01, 0x00, 0x00, 0x00};   /* Command2关闭 */
static const uint8_t st7701_madctl[1]     = {0x00};                           /* MADCTL: RGB顺序,不镜像 */
static const uint8_t st7701_colmod[1]     = {0x50};                           /* COLMOD: 16bit(RGB565)接口格式,
                                                                               详见下方说明 */

/*---------------------------------------------------------------------------*/
/* ST7701S 初始化表(P050FWB01-IPS-CTP, 480x854)                               */
/*   来源: 屏厂提供的ESP32参考例程 lcd_init_cmds[]:                          */
/*         ESP32-LCD/IDF/P050FWB01-IPS-CTP/main/Src/lcd.c                    */
/*   格式: 命令|参数个数|参数|发送后延时(ms)                                 */
/*   说明: 与P0397BR009-V5-CTP(480x800)的34条表完全不同, 本表共45条:         */
/*     1) 开头进入Command2页0x13并写0xEF, 而不是先发0x11;                    */
/*     2) BK0 0xB0/0xB1(伽马)与BK1 0xB0~0xD0(电源/VCOM)参数值全部不同;      */
/*     3) BK0/BK1 的0xE0~0xEF(GIP/时序)参数组不同;                          */
/*     4) 表尾顺序为 0xE8(00 0E) -> 0x11+120ms -> 页0x13 0xE8(00 0C)+10ms   */
/*        -> 0xE8(00 00) -> 0xE6(16 7C) -> 0x29+20ms;                       */
/*     5) 全表延时只有 0x11 的120ms 和 0x29 的20ms.                          */
/*---------------------------------------------------------------------------*/
static const uint8_t st7701_p01[5]  = {0x77, 0x01, 0x00, 0x00, 0x13};
static const uint8_t st7701_p02[1]  = {0x08};
static const uint8_t st7701_p03[5]  = {0x77, 0x01, 0x00, 0x00, 0x10};
static const uint8_t st7701_p04[2]  = {0xE9, 0x03};
static const uint8_t st7701_p05[2]  = {0x0C, 0x02};
static const uint8_t st7701_p06[2]  = {0x10, 0x06};
static const uint8_t st7701_p07[1]  = {0x00};
static const uint8_t st7701_p08[1]  = {0x18};
static const uint8_t st7701_p09[16] = {0x40, 0x0B, 0x58, 0x0C, 0x11, 0x06, 0x0B, 0x08, 0x09, 0x26, 0x06, 0x15, 0x18, 0x6A, 0x6E, 0x4F};
static const uint8_t st7701_p10[16] = {0x40, 0x11, 0x57, 0x0D, 0x11, 0x07, 0x0B, 0x09, 0x08, 0x26, 0x05, 0xD3, 0x0D, 0x6B, 0x6E, 0x4F};
static const uint8_t st7701_p11[5]  = {0x77, 0x01, 0x00, 0x00, 0x11};
static const uint8_t st7701_p12[1]  = {0x56};
static const uint8_t st7701_p13[1]  = {0x3A};
static const uint8_t st7701_p14[1]  = {0x87};
static const uint8_t st7701_p15[1]  = {0x80};
static const uint8_t st7701_p16[1]  = {0x4E};
static const uint8_t st7701_p17[1]  = {0x85};
static const uint8_t st7701_p18[1]  = {0x10};
static const uint8_t st7701_p19[1]  = {0x10};
static const uint8_t st7701_p20[1]  = {0x03};
static const uint8_t st7701_p21[1]  = {0x89};
static const uint8_t st7701_p22[1]  = {0x78};
static const uint8_t st7701_p23[1]  = {0x78};
static const uint8_t st7701_p24[1]  = {0x88};
static const uint8_t st7701_p25[3]  = {0x00, 0x00, 0x02};
static const uint8_t st7701_p26[11] = {0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x20, 0x20};
static const uint8_t st7701_p27[13] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static const uint8_t st7701_p28[4]  = {0x00, 0x00, 0x33, 0x00};
static const uint8_t st7701_p29[2]  = {0x22, 0x00};
static const uint8_t st7701_p30[16] = {0x04, 0x5C, 0xA0, 0xA0, 0x06, 0x5C, 0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static const uint8_t st7701_p31[4]  = {0x00, 0x00, 0x33, 0x00};
static const uint8_t st7701_p32[2]  = {0x22, 0x00};
static const uint8_t st7701_p33[16] = {0x05, 0x5C, 0xA0, 0xA0, 0x07, 0x5C, 0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static const uint8_t st7701_p34[7]  = {0x02, 0x00, 0x40, 0x40, 0x00, 0x00, 0x00};
static const uint8_t st7701_p35[2]  = {0x00, 0x00};
static const uint8_t st7701_p36[16] = {0xAA, 0x45, 0x0B, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xB0, 0x54, 0xAA};
static const uint8_t st7701_p37[6]  = {0x08, 0x08, 0x08, 0x45, 0x3F, 0x54};
static const uint8_t st7701_p38[5]  = {0x77, 0x01, 0x00, 0x00, 0x13};
static const uint8_t st7701_p39[2]  = {0x00, 0x0E};
static const uint8_t st7701_p41[5]  = {0x77, 0x01, 0x00, 0x00, 0x13};
static const uint8_t st7701_p42[2]  = {0x00, 0x0C};
static const uint8_t st7701_p43[2]  = {0x00, 0x00};
static const uint8_t st7701_p44[2]  = {0x16, 0x7C};

static const panel_init_cmd_t st7701_init_tbl[] =
{
    {0xFF, 5, st7701_p01, 0},                                          /* 进入Command2页0x13 */
    {0xEF, 1, st7701_p02, 0},
    {0xFF, 5, st7701_p03, 0},                                          /* 进入Command2页0x10 */
    {0xC0, 2, st7701_p04, 0},
    {0xC1, 2, st7701_p05, 0},
    {0xC2, 2, st7701_p06, 0},
    {0xC7, 1, st7701_p07, 0},
    {0xCC, 1, st7701_p08, 0},
    {0xB0, 16, st7701_p09, 0},                                         /* 伽马/GIP */
    {0xB1, 16, st7701_p10, 0},                                         /* 伽马/GIP */
    {0xFF, 5, st7701_p11, 0},                                          /* 进入Command2页0x11 */
    {0xB0, 1, st7701_p12, 0},                                          /* 电源/VCOM */
    {0xB1, 1, st7701_p13, 0},
    {0xB2, 1, st7701_p14, 0},
    {0xB3, 1, st7701_p15, 0},
    {0xB5, 1, st7701_p16, 0},
    {0xB7, 1, st7701_p17, 0},
    {0xB8, 1, st7701_p18, 0},
    {0xB9, 1, st7701_p19, 0},
    {0xBC, 1, st7701_p20, 0},
    {0xC0, 1, st7701_p21, 0},
    {0xC1, 1, st7701_p22, 0},
    {0xC2, 1, st7701_p23, 0},
    {0xD0, 1, st7701_p24, 0},
    {0xE0, 3, st7701_p25, 0},                                          /* GIP */
    {0xE1, 11, st7701_p26, 0},
    {0xE2, 13, st7701_p27, 0},
    {0xE3, 4, st7701_p28, 0},
    {0xE4, 2, st7701_p29, 0},
    {0xE5, 16, st7701_p30, 0},
    {0xE6, 4, st7701_p31, 0},
    {0xE7, 2, st7701_p32, 0},
    {0xE8, 16, st7701_p33, 0},
    {0xEB, 7, st7701_p34, 0},
    {0xEC, 2, st7701_p35, 0},
    {0xED, 16, st7701_p36, 0},
    {0xEF, 6, st7701_p37, 0},
    {0xFF, 5, st7701_p38, 0},                                          /* 进入Command2页0x13 */
    {0xE8, 2, st7701_p39, 0},
    {0x11, 0, NULL, 120},                                              /* Sleep Out */
    {0xFF, 5, st7701_p41, 0},                                          /* 进入Command2页0x13 */
    {0xE8, 2, st7701_p42, 10},
    {0xE8, 2, st7701_p43, 0},
    {0xE6, 2, st7701_p44, 0},
    {0x29, 0, NULL, 20},                                               /* Display ON */
};

/**
  * @brief  3线SPI半周期延时(约1us, 对应SCL约500kHz, 与参考实现相同)
  * @note   24MHz主频, 每次循环约4个周期; 修改PANEL_SPI_HALF_LOOPS可调整速度
  * @retval None
  */
static void st7701_spi_delay(void)
{
  volatile uint8_t i = PANEL_SPI_HALF_LOOPS;

  while (i--)
  {
  }
}

/**
  * @brief  发送1个字节(9bit: DC位 + 8bit数据, MSB first)
  * @param  dc   : 0,命令; 1,数据
  * @param  data : 要发送的字节
  * @retval None
  */
static void st7701_spi_byte(uint8_t dc, uint8_t data)
{
  uint16_t frame = (uint16_t)(((uint16_t)(dc & 0x01) << 8) | data);
  uint8_t i;

  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_CS_PIN, GPIO_PIN_RESET);      /* CS有效 */
  st7701_spi_delay();

  for (i = 0; i < 9; i++)
  {
    /* SDA在SCL为低时变化 */
    if (frame & 0x0100)
    {
      HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SDA_PIN, GPIO_PIN_SET);
    }
    else
    {
      HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SDA_PIN, GPIO_PIN_RESET);
    }

    frame <<= 1;                                                      /* MSB first */
    st7701_spi_delay();
    HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SCK_PIN, GPIO_PIN_SET);      /* 上升沿采样 */
    st7701_spi_delay();
    HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SCK_PIN, GPIO_PIN_RESET);    /* 时钟回到空闲低 */
  }

  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SDA_PIN, GPIO_PIN_RESET);      /* SDA回到空闲低 */
  st7701_spi_delay();
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_CS_PIN, GPIO_PIN_SET);         /* CS结束 */
  st7701_spi_delay();
}

/**
  * @brief  发送1条命令+参数
  * @param  cmd  : 命令
  * @param  data : 参数缓冲区(可以为NULL)
  * @param  len  : 参数个数
  * @retval None
  */
static void st7701_spi_cmd(uint8_t cmd, const uint8_t *data, uint8_t len)
{
  st7701_spi_byte(0, cmd);                                             /* DC=0: 命令 */

  while (len--)
  {
    st7701_spi_byte(1, *data++);                                       /* DC=1: 数据 */
  }
}

/**
  * @brief  面板相关IO初始化(READY=0, CS=1, SCL/SDA=0, RST=0)
  * @param  None
  * @retval None
  */
void panel_gpio_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();

  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  GPIO_InitStruct.Pin   = LCD_SCK_PIN | LCD_SDA_PIN | LCD_CS_PIN | LCD_RST_PIN | LCD_READY_PIN;
  HAL_GPIO_Init(LCD_PANEL_PORT, &GPIO_InitStruct);

  /* 1. READY=0; CS=1; SCL/SDA为3线SPI空闲电平(低) */
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_READY_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_CS_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SCK_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SDA_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_RST_PIN, GPIO_PIN_RESET);
}

/**
  * @brief  面板硬件复位(与esp_lcd_st7701的reset时序一致: RST低10ms -> 高, 等120ms)
  * @param  None
  * @retval None
  */
void panel_st7701_reset(void)
{
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_RST_PIN, GPIO_PIN_RESET);     /* 复位有效 */
  HAL_Delay(PANEL_RST_LOW_MS);
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_RST_PIN, GPIO_PIN_SET);       /* 释放复位 */
  HAL_Delay(PANEL_RST_HIGH_MS);

  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_CS_PIN, GPIO_PIN_SET);        /* CS无效 */
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SCK_PIN, GPIO_PIN_RESET);     /* SCL空闲低 */
  HAL_GPIO_WritePin(LCD_PANEL_PORT, LCD_SDA_PIN, GPIO_PIN_RESET);     /* SDA空闲低 */
}

/**
  * @brief  面板初始化: 等待上电 -> 复位 -> 发送初始化表
  * @note   本函数返回后即可置READY=1(内部已包含表格要求的所有延时)
  * @param  None
  * @retval None
  */
void panel_st7701_init(void)
{
  uint32_t i;

  HAL_Delay(PANEL_POWER_ON_MS);                                       /* 2. 等待电源稳定 */

  panel_st7701_reset();                                               /*    复位面板 */

  /* 说明: ST7701S的16bit(RGB565)模式(VIPF=0101)按每通道的**低位脚**取数:
   * R4..R0=DB20..16, G5..G0=DB13..08, B4..B0=DB04..00.
   * 本转接板按标准RGB565接线(H743的R3..R7/G2..G7/B3..B7 -> 面板R0..R4/G0..G5/B0..B4),
   * 所以这里用COLMOD=0x50, 与ESP32参考例程(bits_per_pixel=16)完全一致.
   * 若转接板仍是"高位对高位、低位接地"的旧接法(REV 0.1-DRAFT), 则必须改回0x70(24bit),
   * 否则面板采到的是接地的低位脚, 纯色只是变暗/偏色, 灰度/图片颜色会全乱.
   */
  /* 发送初始化表之前的固定命令 */
  st7701_spi_cmd(0xFF, st7701_bkxsel_dis, 5);                         /* 关闭Command2 */
  st7701_spi_cmd(0x36, st7701_madctl, 1);                             /* MADCTL */
  st7701_spi_cmd(0x3A, st7701_colmod, 1);                             /* COLMOD(16bit/RGB565) */

  /* 3. 发送面板初始化表(含所有必需延时) */
  for (i = 0; i < (sizeof(st7701_init_tbl) / sizeof(st7701_init_tbl[0])); i++)
  {
    st7701_spi_cmd(st7701_init_tbl[i].cmd, st7701_init_tbl[i].data, st7701_init_tbl[i].len);

    if (st7701_init_tbl[i].delay_ms != 0)
    {
      HAL_Delay(st7701_init_tbl[i].delay_ms);
    }
  }
}
