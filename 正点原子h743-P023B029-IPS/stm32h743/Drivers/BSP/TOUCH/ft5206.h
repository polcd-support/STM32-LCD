/**
 ****************************************************************************************************
 * @file        ft5206.h
 * @brief       电容触摸屏驱动(FT5206/FT5426/FT6236/FT6336U/FT6x36系列)
 * @note        FT6236/FT6336U(如P023B029-IPS屏幕模组)与FT5206寄存器兼容, 本驱动同时支持.
 *              触摸使用软件模拟I2C: PH6=SCL, PI3=SDA, PH7=INT, PI8=RST
 ****************************************************************************************************
 */

#ifndef __FT5206_H
#define __FT5206_H

#include "./SYSTEM/sys/sys.h"

/******************************************************************************************/
/* FT5206 INT 和 RST 引脚 定义 */

#define FT5206_RST_GPIO_PORT            GPIOI
#define FT5206_RST_GPIO_PIN             SYS_GPIO_PIN8
#define FT5206_RST_GPIO_CLK_ENABLE()    do{ RCC->AHB4ENR |= 1 << 8; }while(0)   /* PI口时钟使能 */

#define FT5206_INT_GPIO_PORT            GPIOH
#define FT5206_INT_GPIO_PIN             SYS_GPIO_PIN7
#define FT5206_INT_GPIO_CLK_ENABLE()    do{ RCC->AHB4ENR |= 1 << 7; }while(0)   /* PH口时钟使能 */

/* 复位/中断引脚操作 */
#define FT5206_RST(x)   sys_gpio_pin_set(FT5206_RST_GPIO_PORT, FT5206_RST_GPIO_PIN, x)
#define FT5206_INT      sys_gpio_pin_get(FT5206_INT_GPIO_PORT, FT5206_INT_GPIO_PIN)

/* IIC读写命令 */
#define FT5206_CMD_WR               0X70        /* 写命令(最低位为0) */
#define FT5206_CMD_RD               0X71        /* 读命令(最低位为1) */

/* FT5206 部分寄存器定义 */
#define FT5206_DEVIDE_MODE          0x00        /* 模式控制寄存器 */
#define FT5206_REG_NUM_FINGER       0x02        /* 触摸状态寄存器(触摸点数) */
#define FT5206_TP1_REG              0X03        /* 第一个触摸点数据地址 */
#define FT5206_TP2_REG              0X09        /* 第二个触摸点数据地址 */
#define FT5206_TP3_REG              0X0F        /* 第三个触摸点数据地址 */
#define FT5206_TP4_REG              0X15        /* 第四个触摸点数据地址 */
#define FT5206_TP5_REG              0X1B        /* 第五个触摸点数据地址 */

#define FT5206_ID_G_LIB_VERSION     0xA1        /* 版本 */
#define FT5206_ID_G_CHIP_ID         0xA3        /* 芯片ID(FT6236/FT6x36系列: 0x36/0x64) */
#define FT5206_ID_G_VEND_ID         0xA8        /* 厂家ID(FT系列: 0x11) */
#define FT5206_ID_G_MODE            0xA4        /* 中断模式控制寄存器 */
#define FT5206_ID_G_THGROUP         0x80        /* 触摸有效值设置寄存器 */
#define FT5206_ID_G_PERIODACTIVE    0x88        /* 激活状态周期设置寄存器 */

/******************************************************************************************/
/* 触摸数据 */

typedef struct
{
    uint8_t  down;      /* 1: 有触摸; 0: 无触摸 */
    uint8_t  count;     /* 触摸点数 */
    uint16_t x;         /* 触摸点坐标(已换算为屏幕逻辑坐标: 0 ~ lcddev.width-1) */
    uint16_t y;         /* 触摸点坐标(已换算为屏幕逻辑坐标: 0 ~ lcddev.height-1) */
} ft5206_touch_t;

extern ft5206_touch_t ft_touch;     /* 触摸数据(由ft5206_scan更新) */

/******************************************************************************************/
/* 函数申明 */

uint8_t ft5206_wr_reg(uint16_t reg, uint8_t *buf, uint8_t len);    /* 写寄存器 */
void ft5206_rd_reg(uint16_t reg, uint8_t *buf, uint8_t len);        /* 读寄存器 */
uint8_t ft5206_init(void);                                          /* 初始化, 0:成功; 1:失败 */
uint8_t ft5206_scan(void);                                          /* 扫描一次, 1:有触摸 */

#endif
