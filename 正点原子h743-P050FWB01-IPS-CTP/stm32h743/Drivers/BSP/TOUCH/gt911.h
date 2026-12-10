/**
 ****************************************************************************************************
 * @file        gt911.h
 * @brief       GT911电容触摸屏驱动(P050FWB01-IPS-CTP屏幕模组)
 * @note        GT911使用16位寄存器地址, 软件模拟I2C: PH6=SCL, PI3=SDA, PH7=INT, PI8=RST
 *              复位时INT保持低电平, 选中I2C地址0x5D(写0xBA/读0xBB).
 ****************************************************************************************************
 */

#ifndef __GT911_H
#define __GT911_H

#include "./SYSTEM/sys/sys.h"

/******************************************************************************************/
/* GT911 INT 和 RST 引脚 定义 */

#define GT911_RST_GPIO_PORT             GPIOI
#define GT911_RST_GPIO_PIN              SYS_GPIO_PIN8
#define GT911_RST_GPIO_CLK_ENABLE()     do{ RCC->AHB4ENR |= 1 << 8; }while(0)   /* PI口时钟使能 */

#define GT911_INT_GPIO_PORT             GPIOH
#define GT911_INT_GPIO_PIN              SYS_GPIO_PIN7
#define GT911_INT_GPIO_CLK_ENABLE()     do{ RCC->AHB4ENR |= 1 << 7; }while(0)   /* PH口时钟使能 */

/* 复位/中断引脚操作 */
#define GT911_RST(x)    sys_gpio_pin_set(GT911_RST_GPIO_PORT, GT911_RST_GPIO_PIN, x)
#define GT911_INT(x)    sys_gpio_pin_set(GT911_INT_GPIO_PORT, GT911_INT_GPIO_PIN, x)
#define GT911_INT_READ  sys_gpio_pin_get(GT911_INT_GPIO_PORT, GT911_INT_GPIO_PIN)

/* IIC读写命令(7位地址0x5D/0x14, 左移1位) */
#define GT911_CMD_WR_5D             0XBA        /* 0x5D 写 */
#define GT911_CMD_RD_5D             0XBB        /* 0x5D 读 */
#define GT911_CMD_WR_14             0X28        /* 0x14 写 */
#define GT911_CMD_RD_14             0X29        /* 0x14 读 */
#define GT911_CMD_WR                GT911_CMD_WR_5D
#define GT911_CMD_RD                GT911_CMD_RD_5D

/* GT911 16位寄存器定义 */
#define GT911_REG_PRODUCT_ID        0X8140      /* 产品ID(4字节, 正常为"911\0") */
#define GT911_REG_POINT_INFO        0X814E      /* 触摸状态: bit7=坐标就绪, bit3..0=触摸点数 */
#define GT911_REG_POINT1            0X814F      /* 触摸点1(7字节: id,xL,xH,yL,yH,sizeL,sizeH) */
#define GT911_REG_POINT2            0X8157      /* 触摸点2, 后面每点间隔8字节 */
#define GT911_REG_POINT3            0X815F
#define GT911_REG_POINT4            0X8167
#define GT911_REG_POINT5            0X816F
#define GT911_POINT_SIZE            7
#define GT911_TOUCH_POINT_TOTAL     5           /* GT911最多支持5点触控 */

/******************************************************************************************/
/* 触摸数据 */

typedef struct
{
    uint8_t  id;        /* 触点ID */
    uint16_t x;         /* 触摸点坐标(已换算为屏幕逻辑坐标) */
    uint16_t y;
    uint16_t size;      /* 触点面积 */
} gt911_point_t;

typedef struct
{
    uint8_t       down;     /* 1: 有触摸; 0: 无触摸 */
    uint8_t       count;    /* 触摸点数 */
    uint16_t      x;        /* 第1点坐标(兼容原单点demo) */
    uint16_t      y;
    gt911_point_t points[GT911_TOUCH_POINT_TOTAL];  /* 全部触点(已换算方向) */
} gt911_touch_t;

extern gt911_touch_t gt_touch;      /* 触摸数据(由gt911_scan更新) */

/******************************************************************************************/
/* 函数申明 */

uint8_t gt911_wr_reg(uint16_t reg, uint8_t *buf, uint8_t len);      /* 写寄存器(16位地址) */
uint8_t gt911_rd_reg(uint16_t reg, uint8_t *buf, uint8_t len);      /* 读寄存器(16位地址) */
uint8_t gt911_init(void);                                           /* 初始化, 0:成功; 1:失败 */
uint8_t gt911_scan(void);                                           /* 扫描一次, 1:有触摸 */
void gt911_read_pos(uint8_t index, uint16_t *x, uint16_t *y);       /* 取第index个触点(0~count-1) */

#endif
