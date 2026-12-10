/**
 ****************************************************************************************************
 * @file        touch.h
 * @brief       触摸自动识别: GT911(I2C 0x5D) 或 FT5206/FT6236/FT6x36(I2C 0x38)
 * @note        同一块 P050FWB01-IPS-CTP 模组可能配 GT911 或 FT6236, 上电自动探测.
 ****************************************************************************************************
 */

#ifndef __TOUCH_H
#define __TOUCH_H

#include "./SYSTEM/sys/sys.h"

#define TOUCH_NONE      0
#define TOUCH_GT911     1
#define TOUCH_FT6X36    2

typedef struct
{
    uint8_t  type;      /* TOUCH_NONE / TOUCH_GT911 / TOUCH_FT6X36 */
    uint8_t  down;      /* 1: 有触摸 */
    uint8_t  count;     /* 触摸点数 */
    uint16_t x;         /* 第1点坐标(已按lcddev.dir换算) */
    uint16_t y;
} touch_t;

extern touch_t touch;

uint8_t touch_init(void);       /* 0: 找到触摸IC; 1: 未找到 */
uint8_t touch_scan(void);       /* 1: 有触摸 */
const char *touch_name(void);   /* "GT911" / "FT6x36" / "none" */

#endif
