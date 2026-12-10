/**
 ****************************************************************************************************
 * @file        ft5206.c
 * @brief       电容触摸屏驱动(FT5206/FT5426/FT6236/FT6336U/FT6x36系列)
 * @note        使用软件模拟I2C(ctiic): PH6=SCL, PI3=SDA; RST=PI8, INT=PH7
 ****************************************************************************************************
 */

#include "string.h"
#include "./BSP/LCD/lcd.h"
#include "./BSP/LCD/ltdc.h"
#include "./BSP/TOUCH/ctiic.h"
#include "./BSP/TOUCH/ft5206.h"
#include "./SYSTEM/usart/usart.h"
#include "./SYSTEM/delay/delay.h"

ft5206_touch_t ft_touch;                                        /* 触摸数据 */

/* FT5206 5个触摸点对应的寄存器表 */
const uint16_t FT5206_TPX_TBL[5] = {FT5206_TP1_REG, FT5206_TP2_REG, FT5206_TP3_REG, FT5206_TP4_REG, FT5206_TP5_REG};

/**
 * @brief       向FT5206写入一次数据
 * @param       reg : 起始寄存器地址
 * @param       buf : 数据缓存区
 * @param       len : 写数据长度
 * @retval      0, 成功; 1, 失败
 */
uint8_t ft5206_wr_reg(uint16_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    uint8_t ret = 0;

    ct_iic_start();
    ct_iic_send_byte(FT5206_CMD_WR);    /* 发送写命令 */
    ct_iic_wait_ack();
    ct_iic_send_byte(reg & 0XFF);       /* 发送低8位地址 */
    ct_iic_wait_ack();

    for (i = 0; i < len; i++)
    {
        ct_iic_send_byte(buf[i]);       /* 发数据 */
        ret = ct_iic_wait_ack();

        if (ret)break;
    }

    ct_iic_stop();                      /* 产生一个停止条件 */
    return ret;
}

/**
 * @brief       从FT5206读出一次数据
 * @param       reg : 起始寄存器地址
 * @param       buf : 数据缓存区
 * @param       len : 读数据长度
 * @retval      无
 */
void ft5206_rd_reg(uint16_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;

    ct_iic_start();
    ct_iic_send_byte(FT5206_CMD_WR);    /* 发送写命令 */
    ct_iic_wait_ack();
    ct_iic_send_byte(reg & 0XFF);       /* 发送低8位地址 */
    ct_iic_wait_ack();
    ct_iic_start();
    ct_iic_send_byte(FT5206_CMD_RD);    /* 发送读命令 */
    ct_iic_wait_ack();

    for (i = 0; i < len; i++)
    {
        buf[i] = ct_iic_read_byte(i == (len - 1) ? 0 : 1);
    }

    ct_iic_stop();                      /* 产生一个停止条件 */
}

/**
 * @brief       初始化FT5206/FT6236触摸屏
 * @param       无
 * @retval      0, 初始化成功; 1, 初始化失败
 */
uint8_t ft5206_init(void)
{
    uint8_t temp[2];

    FT5206_RST_GPIO_CLK_ENABLE();       /* RST引脚时钟使能 */
    FT5206_INT_GPIO_CLK_ENABLE();       /* INT引脚时钟使能 */

    /* RST引脚模式设置, 推挽输出, 上拉 */
    sys_gpio_set(FT5206_RST_GPIO_PORT, FT5206_RST_GPIO_PIN,
                 SYS_GPIO_MODE_OUT, SYS_GPIO_OTYPE_PP, SYS_GPIO_SPEED_MID, SYS_GPIO_PUPD_PU);

    /* INT引脚模式设置, 输入模式, 上拉 */
    sys_gpio_set(FT5206_INT_GPIO_PORT, FT5206_INT_GPIO_PIN,
                 SYS_GPIO_MODE_IN, SYS_GPIO_OTYPE_PP, SYS_GPIO_SPEED_MID, SYS_GPIO_PUPD_PU);

    ct_iic_init();                      /* 初始化电容屏的I2C总线 */
    FT5206_RST(0);                      /* 复位 */
    delay_ms(20);
    FT5206_RST(1);                      /* 释放复位 */
    delay_ms(50);

    temp[0] = 0;
    ft5206_wr_reg(FT5206_DEVIDE_MODE, temp, 1);         /* 进入正常操作模式 */
    ft5206_wr_reg(FT5206_ID_G_MODE, temp, 1);           /* 查询模式 */
    temp[0] = 22;                                       /* 触摸有效值, 22, 越小越灵敏 */
    ft5206_wr_reg(FT5206_ID_G_THGROUP, temp, 1);        /* 设置触摸有效值 */
    temp[0] = 12;                                       /* 激活周期, 不能小于12, 最大14 */
    ft5206_wr_reg(FT5206_ID_G_PERIODACTIVE, temp, 1);

    /* 读取版本号, 参考值:0X3003 (FT5206/FT5426) */
    ft5206_rd_reg(FT5206_ID_G_LIB_VERSION, &temp[0], 2);

    if ((temp[0] == 0X30 && temp[1] == 0X03) || temp[1] == 0X01 || temp[1] == 0X02 || (temp[0] == 0X00 && temp[1] == 0X00))
    {
        printf("CTP ID:%x\r\n", ((uint16_t)temp[0] << 8) + temp[1]);
        return 0;
    }

    /* FT6236/FT6x36系列(版本号与FT5206不同): 用芯片ID/厂家ID判定 */
    ft5206_rd_reg(FT5206_ID_G_CHIP_ID, &temp[0], 1);
    ft5206_rd_reg(FT5206_ID_G_VEND_ID, &temp[1], 1);

    if ((temp[0] == 0X36) || (temp[0] == 0X64) || (temp[0] == 0X06) || (temp[0] == 0X33) || (temp[1] == 0X11))
    {
        printf("CTP ID:%x, VEND ID:%x\r\n", temp[0], temp[1]);
        return 0;
    }

    return 1;
}

/**
 * @brief       扫描触摸屏(查询方式)
 * @note        无触摸时节流(每10次调用检测1次), 降低CPU占用; 有触摸时连续检测, 保证画线连续
 * @param       无
 * @retval      1, 有触摸; 0, 无触摸
 */
uint8_t ft5206_scan(void)
{
    uint8_t buf[4];
    uint8_t sta = 0;
    static uint8_t idle_cnt = 0;

    ft_touch.down = 0;
    ft_touch.count = 0;

    if (idle_cnt > 0)                   /* 空闲节流: 直接返回 */
    {
        idle_cnt--;
        return 0;
    }

    ft5206_rd_reg(FT5206_REG_NUM_FINGER, &sta, 1);      /* 读取触摸点状态 */
    sta &= 0X0F;

    if ((sta == 0) || (sta > 5))
    {
        idle_cnt = 10;                  /* 无触摸: 后面10次调用直接返回 */
        return 0;
    }

    ft5206_rd_reg(FT5206_TP1_REG, buf, 4);              /* 读取第1个触摸点坐标 */

    if ((buf[0] & 0XF0) != 0X80)        /* 必须是contact事件, 才认为有效 */
    {
        return 0;
    }

    ft_touch.count = sta;
    ft_touch.down = 1;

    if (lcddev.dir)                     /* 原生方向(dir=1, 480*360): 触摸坐标与逻辑坐标一致 */
    {
        ft_touch.x = ((uint16_t)(buf[0] & 0X0F) << 8) + buf[1];
        ft_touch.y = ((uint16_t)(buf[2] & 0X0F) << 8) + buf[3];
    }
    else                                /* 旋转方向(dir=0, 360*480): 逻辑坐标旋转90度 */
    {
        ft_touch.y = ((uint16_t)(buf[0] & 0X0F) << 8) + buf[1];
        ft_touch.x = lcdltdc.pheight - 1 - (((uint16_t)(buf[2] & 0X0F) << 8) + buf[3]);
    }

    return 1;
}
