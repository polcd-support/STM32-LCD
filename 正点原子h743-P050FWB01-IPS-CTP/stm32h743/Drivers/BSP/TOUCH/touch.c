/**
 ****************************************************************************************************
 * @file        touch.c
 * @brief       触摸自动识别: 先按 GT911(0x5D) 探测, 失败再按 FT5206/FT6236(0x38) 探测
 * @note        两条驱动都用软件I2C: PH6=SCL, PI3=SDA, PH7=INT, PI8=RST
 ****************************************************************************************************
 */

#include "stdio.h"
#include "./BSP/TOUCH/touch.h"
#include "./BSP/TOUCH/gt911.h"
#include "./BSP/TOUCH/ft5206.h"

touch_t touch;

/**
 * @brief       初始化触摸屏(自动识别GT911/FT6x36)
 * @param       无
 * @retval      0, 找到触摸IC; 1, 未找到
 */
uint8_t touch_init(void)
{
    touch.type = TOUCH_NONE;
    touch.down = 0;
    touch.count = 0;
    touch.x = 0;
    touch.y = 0;

    /* 先试GT911(地址0x5D): 复位时INT=0选中0x5D, 读0x8140应为"911" */
    if (gt911_init() == 0)
    {
        touch.type = TOUCH_GT911;
        printf("CTP: GT911 (0x5D)\r\n");
        return 0;
    }

    /* GT911不在, 再试FT5206/FT6236/FT6x36(地址0x38) */
    if (ft5206_init() == 0)
    {
        touch.type = TOUCH_FT6X36;
        printf("CTP: FT6x36 (0x38)\r\n");
        return 0;
    }

    printf("CTP: none (check J5 FPC orientation / 3V3 / pull-ups)\r\n");
    return 1;
}

/**
 * @brief       扫描触摸屏
 * @param       无
 * @retval      1, 有触摸; 0, 无触摸
 */
uint8_t touch_scan(void)
{
    touch.down = 0;
    touch.count = 0;

    if (touch.type == TOUCH_GT911)
    {
        if (gt911_scan())
        {
            touch.down = 1;
            touch.count = gt_touch.count;
            touch.x = gt_touch.x;
            touch.y = gt_touch.y;
            return 1;
        }
    }
    else if (touch.type == TOUCH_FT6X36)
    {
        if (ft5206_scan())
        {
            touch.down = 1;
            touch.count = ft_touch.count;
            touch.x = ft_touch.x;
            touch.y = ft_touch.y;
            return 1;
        }
    }

    return 0;
}

/**
 * @brief       返回当前触摸IC名称
 * @param       无
 * @retval      字符串
 */
const char *touch_name(void)
{
    if (touch.type == TOUCH_GT911)
    {
        return "GT911";
    }

    if (touch.type == TOUCH_FT6X36)
    {
        return "FT6x36";
    }

    return "none";
}
