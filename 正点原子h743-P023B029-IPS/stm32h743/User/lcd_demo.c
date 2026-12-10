/**
 ****************************************************************************************************
 * @file        lcd_demo.c
 * @brief       P023B029-IPS(480*360) RGB屏 + FT6336U电容触摸 演示程序
 * @note        与 stm32g0b1rc-P035M075-IPS-CTP 工程的 lcd_demo.c 保持一致, 演示流程:
 *                LOGO -> 文字(24/16/32*32汉字) -> 纯色(RGBW黑) -> 彩条(8色) -> 灰阶(横4块)
 *                -> 触摸画板(右下角Clear按钮清屏)
 *              屏幕的SPI初始化由转接板上的PY32F002A完成(工程: py32f002/P023B029_Init),
 *              H743只负责LTDC时序、触摸与背光; lcd_init()内部会等PY32的READY信号后才开背光.
 ****************************************************************************************************
 */

#include "./BSP/LCD/lcd.h"
#include "./BSP/TOUCH/ft5206.h"
#include "./SYSTEM/delay/delay.h"
#include "./SYSTEM/usart/usart.h"
#include "lcd_demo.h"
#include "pic.h"

/* 各状态显示时间(ms) */
#define LOGO_DURATION           3000
#define TEXT_DURATION           2000
#define COLOR_FULL_INTERVAL     1000
#define EFFECT_DURATION         3000

/* 数据位测试模式: 1=开机只显示"逐位测试屏"(排查RGB数据线位顺序), 0=正常演示 */
#define LCD_BIT_TEST            0

/* 灰度单页调试: 1=只显示4块灰阶诊断页并停住(便于拍照), 0=正常演示 */
#define LCD_GRAY_ONLY           0

/* 清屏按钮尺寸 */
#define BTN_WIDTH               60
#define BTN_HEIGHT              30

/* 彩条颜色数 */
#define COLOR_BAR_NUM           8

#define SCREEN_WIDTH            (lcddev.width)
#define SCREEN_HEIGHT           (lcddev.height)

/* RGB888 -> RGB565 */
#define RGB565(r, g, b)         (((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))

/* 状态定义 */
typedef enum
{
    STATE_LOGO = 0,         /* LOGO */
    STATE_TEXT,             /* 文字 */
    STATE_COLOR_FULL,       /* 纯色刷屏 */
    STATE_COLOR_BAR,        /* 彩条 */
    STATE_GRAYSCALE,        /* 灰阶: 横向4块 */
    STATE_HANDWRITING       /* 触摸画板 */
} demo_state_t;

/**
 * @brief       全屏填充指定颜色
 * @param       color: 颜色值(RGB565)
 * @retval      无
 */
static void demo_fill(uint16_t color)
{
    lcd_fill(0, 0, lcddev.width - 1, lcddev.height - 1, color);
}

/**
 * @brief       显示图片(与参考工程 LCD_ShowPicture 对应, 本工程直接写帧缓存)
 * @param       x,y         : 起始坐标
 * @param       width,height: 图片宽高(像素)
 * @param       pic         : 图片数据(RGB888, 前8字节为图片头)
 * @retval      无
 */
static void demo_show_picture(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *pic)
{
    uint16_t i, j;
    const uint8_t *p = pic + 8;         /* 跳过8字节图片头 */

    for (j = 0; j < height; j++)
    {
        for (i = 0; i < width; i++)
        {
            /* 注意: 这份图片数据是按BGR存放的(参考工程把它原样发给它那块BGR面板),
             * 本板面板颜色已确认是标准RGB, 所以要交换R/B, 才是厂家logo本来的深蓝色 */
            lcd_draw_point(x + i, y + j, RGB565(p[2], p[1], p[0]));
            p += 3;
        }
    }
}

/**
 * @brief       绘制彩条(8色竖条, 等分屏宽)
 * @param       无
 * @retval      无
 */
static void demo_color_bars(void)
{
    const uint16_t colors[COLOR_BAR_NUM] = {RED, GREEN, BLUE, YELLOW, CYAN, MAGENTA, BLACK, WHITE};
    uint16_t bar_width = SCREEN_WIDTH / COLOR_BAR_NUM;
    uint8_t i;

    for (i = 0; i < COLOR_BAR_NUM; i++)
    {
        lcd_fill(i * bar_width, 0, ((i + 1) * bar_width) - 1, SCREEN_HEIGHT - 1, colors[i]);
    }
}

/**
 * @brief       绘制灰阶: 4块横向大色块(白/75%/50%/25%)
 * @note        大色块没有15px竖条边界, 避免条边界/相机在细竖条上产生彩色竖线
 * @param       无
 * @retval      无
 */
static void demo_grayscale(void)
{
    const uint8_t levels[4] = {255, 191, 128, 64};
    uint16_t band = SCREEN_HEIGHT / 4;
    uint16_t y0, y1, color;
    uint8_t i;

    for (i = 0; i < 4; i++)
    {
        y0 = i * band;
        y1 = (i == 3) ? (SCREEN_HEIGHT - 1) : (y0 + band - 1);
        color = RGB565(levels[i], levels[i], levels[i]);
        lcd_fill(0, y0, SCREEN_WIDTH - 1, y1, color);
        printf("PATCH %d y=%3d..%3d val=0x%04X (R%2d G%2d B%2d)\r\n",
               i, y0, y1, color, (color >> 11) & 31, (color >> 5) & 63, color & 31);
    }
}

/**
 * @brief       绘制清屏按钮(右下角)
 * @param       无
 * @retval      无
 */
static void demo_clear_button(void)
{
    lcd_fill(SCREEN_WIDTH - BTN_WIDTH, SCREEN_HEIGHT - BTN_HEIGHT,
             SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, GRAY);

    g_back_color = GRAY;        /* 字体背景色 */
    lcd_show_string(SCREEN_WIDTH - BTN_WIDTH + 5, SCREEN_HEIGHT - BTN_HEIGHT + 8,
                    SCREEN_WIDTH, BTN_HEIGHT, 16, "Clear", BLACK);
    g_back_color = BLACK;
}

/**
 * @brief       判断坐标是否在清屏按钮内
 * @param       x,y: 坐标
 * @retval      1, 在按钮内; 0, 不在
 */
static uint8_t demo_touch_in_button(uint16_t x, uint16_t y)
{
    return (x >= (SCREEN_WIDTH - BTN_WIDTH)) && (y >= (SCREEN_HEIGHT - BTN_HEIGHT));
}

/**
 * @brief       画粗线(与参考工程 LCD_DrawThickLine 一致: 沿线画实心圆)
 * @param       x1,y1,x2,y2 : 起止坐标
 * @param       color       : 颜色
 * @param       size        : 线半径
 * @retval      无
 */
static void demo_thick_line(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color, uint8_t size)
{
    uint16_t t;
    int xerr = 0, yerr = 0, delta_x, delta_y, distance;
    int incx, incy, uRow, uCol;

    if ((x1 < size) || (x2 < size) || (y1 < size) || (y2 < size))return;

    delta_x = x2 - x1;
    delta_y = y2 - y1;
    uRow = x1;
    uCol = y1;

    if (delta_x > 0)incx = 1;
    else if (delta_x == 0)incx = 0;
    else { incx = -1; delta_x = -delta_x; }

    if (delta_y > 0)incy = 1;
    else if (delta_y == 0)incy = 0;
    else { incy = -1; delta_y = -delta_y; }

    if (delta_x > delta_y)distance = delta_x;
    else distance = delta_y;

    for (t = 0; t <= (uint16_t)(distance + 1); t++)
    {
        lcd_fill_circle(uRow, uCol, size, color);

        xerr += delta_x;
        yerr += delta_y;

        if (xerr > distance)
        {
            xerr -= distance;
            uRow += incx;
        }

        if (yerr > distance)
        {
            yerr -= distance;
            uCol += incy;
        }
    }
}

#if LCD_BIT_TEST
/**
 * @brief       数据位顺序测试屏
 * @note        黑底上画3行方块, 每行只点亮"我们的一根数据线":
 *                R行5个 = R0..R4 (码值 1<<(11+k))
 *                G行6个 = G0..G5 (码值 1<<(5+k))
 *                B行5个 = B0..B4 (码值 1<<(k))
 *              方块从左到右按"码值从小到大"排列, 每块60*60, 间隔20;
 *              正常接线时每行应"从左到右越来越亮"; 若越来越暗=整行反了, 忽明忽暗=顺序乱.
 *              串口会打印每个方块的位置和码值, 便于和照片对应.
 * @param       无
 * @retval      无
 */
static void demo_bit_test(void)
{
    const uint16_t sq = 60, gap = 20, rowgap = 60;
    const uint16_t y0 = (SCREEN_HEIGHT - (3 * sq + 2 * rowgap)) / 2;
    uint16_t x, y;
    uint8_t ch, k, n, num;
    uint16_t color;
    char    name[3] = {'R', 'G', 'B'};

    printf("BIT TEST: 方块60x60 间隔20, 行R(%d) G(%d) B(%d), y0=%d\r\n", 5, 6, 5, y0);

    demo_fill(BLACK);

    for (ch = 0; ch < 3; ch++)
    {
        num = (ch == 1) ? 6 : 5;                        /* G有6位, R/B各5位 */
        y = y0 + ch * (sq + rowgap);

        for (n = 0; n < num; n++)
        {
            if (ch == 0)      color = (uint16_t)(1 << (11 + n));    /* R0..R4 */
            else if (ch == 1) color = (uint16_t)(1 << (5 + n));     /* G0..G5 */
            else              color = (uint16_t)(1 << n);           /* B0..B4 */

            x = (SCREEN_WIDTH - (num * sq + (num - 1) * gap)) / 2 + n * (sq + gap);
            lcd_fill(x, y, x + sq - 1, y + sq - 1, color);
            printf("BIT %c%d  pos=(%3d,%3d) code=0x%04X\r\n", name[ch], n, x, y, color);
        }
    }
    printf("BIT TEST 完成(静止画面)\r\n");
}
#endif

/**
 * @brief       屏幕+触摸演示程序
 * @note        内部死循环, 不返回
 * @param       无
 * @retval      无
 */
void lcd_demo(void)
{
    demo_state_t state = STATE_LOGO;
    const uint16_t full_color[5] = {RED, GREEN, BLUE, WHITE, BLACK};
    uint16_t last_x = 0xFFFF, last_y = 0xFFFF;
    uint8_t color_index = 0;

    lcd_init();                                     /* LCD(LTDC)初始化: 内部等PY32 READY后才开背光 */
    printf("LCD ID:%04X, %dx%d\r\n", lcddev.id, lcddev.width, lcddev.height);

    if (ft5206_init() == 0)
    {
        printf("CTP OK\r\n");
    }
    else
    {
        printf("CTP ERROR\r\n");
    }

    g_back_color = BLACK;                           /* 字体背景色为黑 */
    demo_fill(BLACK);
    delay_ms(100);

#if LCD_GRAY_ONLY
    printf("GRAY ONLY patches: white/75%%/50%%/25%%, width=%d\r\n", SCREEN_WIDTH);
    demo_grayscale();
    while (1)
    {
        delay_ms(1000);
    }
#endif

#if LCD_BIT_TEST
    demo_bit_test();                                /* 逐位测试屏(静止) */
#endif

    while (1)
    {
        switch (state)
        {
            case STATE_LOGO:                        /* 1. LOGO */
                printf("STATE: LOGO\r\n");
                demo_show_picture(0, 0, LOGO_PIC_WIDTH, LOGO_PIC_HEIGHT, gImage_logo);
                delay_ms(LOGO_DURATION);
                demo_fill(BLACK);
                state = STATE_TEXT;
                break;

            case STATE_TEXT:                        /* 2. 文字 */
                printf("STATE: TEXT\r\n");
                lcd_show_string(20, 50, SCREEN_WIDTH, 24, 24, "STM32 Display", WHITE);
                lcd_show_string(30, 100, SCREEN_WIDTH, 16, 16, "Multi-Size Text", BLUE);
                lcd_show_chinese(80, 150, (uint8_t *)"浦洋液晶", RED, BLACK, 32, 0);
                delay_ms(TEXT_DURATION);
                demo_fill(BLACK);
                color_index = 0;
                state = STATE_COLOR_FULL;
                break;

            case STATE_COLOR_FULL:                  /* 3. 纯色刷屏 */
                printf("STATE: COLOR_FULL val=0x%04X\r\n", full_color[color_index]);
                demo_fill(full_color[color_index]);
                delay_ms(COLOR_FULL_INTERVAL);

                if (++color_index > 4)
                {
                    color_index = 0;
                    state = STATE_COLOR_BAR;
                }
                break;

            case STATE_COLOR_BAR:                   /* 4. 彩条 */
                printf("STATE: COLOR_BAR (R,G,B,Y,C,M,K,W 各%d列)\r\n", SCREEN_WIDTH / COLOR_BAR_NUM);
                demo_color_bars();
                delay_ms(EFFECT_DURATION);
                demo_fill(BLACK);
                state = STATE_GRAYSCALE;
                break;

            case STATE_GRAYSCALE:                   /* 5. 灰阶: 横向4块 */
                printf("STATE: GRAYSCALE 4块 (白/75%%/50%%/25%%)\r\n");
                demo_grayscale();
                delay_ms(EFFECT_DURATION);
                demo_fill(BLACK);
                demo_clear_button();
                last_x = last_y = 0xFFFF;
                state = STATE_HANDWRITING;
                break;

            case STATE_HANDWRITING:                 /* 6. 触摸画板 */
                printf("STATE: HANDWRITING\r\n");
                if (ft5206_scan())                  /* 有触摸 */
                {
                    if (last_x != 0xFFFF)           /* 与上一点连线 */
                    {
                        demo_thick_line(last_x, last_y, ft_touch.x, ft_touch.y, WHITE, 2);
                    }

                    last_x = ft_touch.x;
                    last_y = ft_touch.y;

                    if (demo_touch_in_button(last_x, last_y))       /* 点Clear按钮: 清屏 */
                    {
                        demo_fill(BLACK);
                        demo_clear_button();
                        last_x = last_y = 0xFFFF;
                    }
                }
                else
                {
                    last_x = last_y = 0xFFFF;       /* 抬手后重新起笔 */
                }
                break;

            default:
                state = STATE_LOGO;
                break;
        }
    }
}
