/**
 ****************************************************************************************************
 * @file        main.c
 * @brief       P0397BR009-V5-CTP(480*800) RGB屏 + FT6236 电容触摸 演示
 * @note        硬件: 正点原子阿波罗STM32H743 + H743_RGB_Adapter转接板 + P0397BR009-V5-CTP屏幕
 *              屏幕的SPI初始化由转接板上的PY32F002A完成(见 py32f002/P0397BR009_Init工程);
 *              H743只负责LTDC时序、电容触摸和背光, 并在LTDC初始化时等待PY32的READY信号,
 *              确认面板初始化完成后才打开背光.
 *
 *              硬件资源:
 *              LTDC      : RGB565 480*800, 帧缓存放外部SDRAM(0XC0000000)
 *              触摸      : FT6236(电容屏), 软件模拟I2C(PH6=SCL, PI3=SDA, PH7=INT, PI8=RST)
 *              背光      : PB5(TIM3_CH2 PWM, 受PY32 READY信号门控)
 *              调试串口  : USART1(PA9/PA10), 115200
 ****************************************************************************************************
 */

#include "./SYSTEM/sys/sys.h"
#include "./SYSTEM/usart/usart.h"
#include "./SYSTEM/delay/delay.h"
#include "./BSP/SDRAM/sdram.h"
#include "lcd_demo.h"

int main(void)
{
    sys_stm32_clock_init(160, 5, 2, 4);     /* 设置时钟, 400MHz */
    delay_init(400);                        /* 延时初始化 */
    usart_init(100, 115200);                /* 串口1初始化为115200, printf用 */
    sdram_init();                           /* 初始化SDRAM(帧缓存存放在SDRAM中) */

    lcd_demo();                             /* 屏幕+触摸演示程序(内部死循环) */

    while (1)
    {
    }
}
