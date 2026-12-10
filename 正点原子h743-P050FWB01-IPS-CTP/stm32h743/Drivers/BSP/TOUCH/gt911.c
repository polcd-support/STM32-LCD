/**
 ****************************************************************************************************
 * @file        gt911.c
 * @brief       GT911电容触摸屏驱动(P050FWB01-IPS-CTP屏幕模组)
 * @note        16位寄存器地址 + 软件模拟I2C(ctiic): PH6=SCL, PI3=SDA, PH7=INT, PI8=RST
 *              初始化时INT=0并复位, 选中GT911的I2C地址0x5D, 与屏厂ESP32参考例程一致.
 ****************************************************************************************************
 */

#include "string.h"
#include "./BSP/LCD/lcd.h"
#include "./BSP/LCD/ltdc.h"
#include "./BSP/TOUCH/ctiic.h"
#include "./BSP/TOUCH/gt911.h"
#include "./SYSTEM/usart/usart.h"
#include "./SYSTEM/delay/delay.h"

gt911_touch_t gt_touch;                                         /* 触摸数据 */
static uint8_t gt911_wr_cmd = GT911_CMD_WR_5D;                  /* 当前写地址(0x5D/0x14) */
static uint8_t gt911_rd_cmd = GT911_CMD_RD_5D;                  /* 当前读地址 */

/**
 * @brief       向GT911写入数据(16位寄存器地址)
 * @param       reg : 寄存器地址(高字节先发)
 * @param       buf : 数据缓存区
 * @param       len : 写数据长度
 * @retval      0, 成功; 1, 失败
 */
uint8_t gt911_wr_reg(uint16_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    uint8_t ret = 0;

    ct_iic_start();
    ct_iic_send_byte(gt911_wr_cmd);     /* 发送写命令 */
    ret |= ct_iic_wait_ack();
    ct_iic_send_byte(reg >> 8);         /* 寄存器地址高8位 */
    ret |= ct_iic_wait_ack();
    ct_iic_send_byte(reg & 0XFF);       /* 寄存器地址低8位 */
    ret |= ct_iic_wait_ack();

    for (i = 0; i < len; i++)
    {
        ct_iic_send_byte(buf[i]);       /* 发数据 */
        ret |= ct_iic_wait_ack();
    }

    ct_iic_stop();                      /* 产生一个停止条件 */
    return ret;
}

/**
 * @brief       从GT911读出数据(16位寄存器地址)
 * @param       reg : 寄存器地址(高字节先发)
 * @param       buf : 数据缓存区
 * @param       len : 读数据长度
 * @retval      0, 成功; 1, 失败(有NACK)
 */
uint8_t gt911_rd_reg(uint16_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    uint8_t ret = 0;

    ct_iic_start();
    ct_iic_send_byte(gt911_wr_cmd);     /* 发送写命令 */
    ret |= ct_iic_wait_ack();
    ct_iic_send_byte(reg >> 8);         /* 寄存器地址高8位 */
    ret |= ct_iic_wait_ack();
    ct_iic_send_byte(reg & 0XFF);       /* 寄存器地址低8位 */
    ret |= ct_iic_wait_ack();
    ct_iic_start();                     /* 重复起始 */
    ct_iic_send_byte(gt911_rd_cmd);     /* 发送读命令 */
    ret |= ct_iic_wait_ack();

    for (i = 0; i < len; i++)
    {
        buf[i] = ct_iic_read_byte(i == (len - 1) ? 0 : 1);
    }

    ct_iic_stop();                      /* 产生一个停止条件 */
    return ret;
}

/**
 * @brief       读产品ID并校验
 * @retval      0, ID为"911"; 1, 无应答或ID不匹配
 */
static uint8_t gt911_check_id(void)
{
    uint8_t id[4] = {0};

    if (gt911_rd_reg(GT911_REG_PRODUCT_ID, id, 4))
    {
        return 1;
    }

    printf("CTP ID(%02X):%c%c%c\r\n", gt911_wr_cmd >> 1, id[0], id[1], id[2]);

    return ((id[0] == '9') && (id[1] == '1') && (id[2] == '1')) ? 0 : 1;
}

/**
 * @brief       初始化GT911触摸屏
 * @note        复位时序: INT=0 -> RST=0(10ms) -> RST=1 -> 等120ms
 *              -> 释放INT(输入上拉) -> 读产品ID(应为"911")
 *              0x5D无应答时再试0x14(模块INT未接或被上拉时的地址)
 * @param       无
 * @retval      0, 初始化成功; 1, 初始化失败
 */
uint8_t gt911_init(void)
{

    GT911_RST_GPIO_CLK_ENABLE();        /* RST引脚时钟使能 */
    GT911_INT_GPIO_CLK_ENABLE();        /* INT引脚时钟使能 */

    /* INT先配置为开漏输出并拉低(复位期间决定I2C地址0x5D; 开漏避免与FT6x36的INT输出冲突) */
    sys_gpio_set(GT911_INT_GPIO_PORT, GT911_INT_GPIO_PIN,
                 SYS_GPIO_MODE_OUT, SYS_GPIO_OTYPE_OD, SYS_GPIO_SPEED_MID, SYS_GPIO_PUPD_PU);
    GT911_INT(0);

    /* RST配置为推挽输出 */
    sys_gpio_set(GT911_RST_GPIO_PORT, GT911_RST_GPIO_PIN,
                 SYS_GPIO_MODE_OUT, SYS_GPIO_OTYPE_PP, SYS_GPIO_SPEED_MID, SYS_GPIO_PUPD_PU);

    ct_iic_init();                      /* 初始化电容屏的I2C总线 */

    GT911_RST(0);                       /* 复位有效 */
    delay_ms(10);
    GT911_RST(1);                       /* 释放复位, INT=0 -> 地址0x5D */
    delay_ms(120);

    /* 复位完成后INT释放为输入(上拉), GT911作为中断输出驱动该脚 */
    sys_gpio_set(GT911_INT_GPIO_PORT, GT911_INT_GPIO_PIN,
                 SYS_GPIO_MODE_IN, SYS_GPIO_OTYPE_PP, SYS_GPIO_SPEED_MID, SYS_GPIO_PUPD_PU);

    gt911_wr_cmd = GT911_CMD_WR_5D;
    gt911_rd_cmd = GT911_CMD_RD_5D;

    if (gt911_check_id() == 0)
    {
        printf("CTP: GT911 (0x5D)\r\n");
        return 0;
    }

    gt911_wr_cmd = GT911_CMD_WR_14;
    gt911_rd_cmd = GT911_CMD_RD_14;

    if (gt911_check_id() == 0)
    {
        printf("CTP: GT911 (0x14)\r\n");
        return 0;
    }

    printf("CTP: GT911 no ACK at 0x5D/0x14\r\n");
    return 1;
}

/**
 * @brief       扫描触摸屏(查询方式)
 * @note        读0x814E状态: bit7=坐标就绪, bit3..0=触摸点数; 读完后写0清除,
 *              否则GT911不会更新下一帧坐标.
 * @param       无
 * @retval      1, 有触摸; 0, 无触摸
 */
uint8_t gt911_scan(void)
{
    static const uint16_t point_reg[GT911_TOUCH_POINT_TOTAL] =
    {
        GT911_REG_POINT1, GT911_REG_POINT2, GT911_REG_POINT3, GT911_REG_POINT4, GT911_REG_POINT5
    };
    uint8_t  sta = 0;
    uint8_t  buf[GT911_POINT_SIZE];
    uint8_t  zero = 0;
    uint8_t  i;
    uint16_t raw_x, raw_y;

    gt_touch.down = 0;
    gt_touch.count = 0;

    if (gt911_rd_reg(GT911_REG_POINT_INFO, &sta, 1))
    {
        return 0;                       /* I2C错误 */
    }

    if ((sta & 0X80) == 0)              /* 坐标未就绪 */
    {
        return 0;
    }

    gt_touch.count = sta & 0X0F;

    if ((gt_touch.count == 0) || (gt_touch.count > GT911_TOUCH_POINT_TOTAL))
    {
        gt911_wr_reg(GT911_REG_POINT_INFO, &zero, 1);   /* 清除就绪标志 */
        gt_touch.count = 0;
        return 0;
    }

    /* 读取全部有效触点(reference: GT911_touched 的 points_info[]) */
    for (i = 0; i < gt_touch.count; i++)
    {
        if (gt911_rd_reg(point_reg[i], buf, GT911_POINT_SIZE))
        {
            gt911_wr_reg(GT911_REG_POINT_INFO, &zero, 1);
            gt_touch.count = 0;
            return 0;
        }

        raw_x = ((uint16_t)buf[2] << 8) + buf[1];          /* buf[0]=track id */
        raw_y = ((uint16_t)buf[4] << 8) + buf[3];

        gt_touch.points[i].id   = buf[0];
        gt_touch.points[i].size = ((uint16_t)buf[6] << 8) + buf[5];

        if (lcddev.dir)                 /* 竖屏(dir=1): 触摸坐标与屏幕逻辑坐标一致 */
        {
            gt_touch.points[i].x = raw_x;
            gt_touch.points[i].y = raw_y;
        }
        else                            /* 横屏(dir=0): 面板竖屏扫描, 逻辑坐标旋转90度 */
        {
            gt_touch.points[i].y = raw_x;
            gt_touch.points[i].x = lcdltdc.pheight - 1 - raw_y;
        }
    }

    gt_touch.down = 1;
    gt_touch.x = gt_touch.points[0].x;  /* 第1点, 兼容单点demo */
    gt_touch.y = gt_touch.points[0].y;

    gt911_wr_reg(GT911_REG_POINT_INFO, &zero, 1);           /* 清除就绪标志 */

    return 1;
}

/**
 * @brief       读取第index个触点坐标(已换算方向)
 * @param       index : 触点下标 0 ~ gt_touch.count-1
 * @param       x/y   : 输出坐标
 * @retval      无
 */
void gt911_read_pos(uint8_t index, uint16_t *x, uint16_t *y)
{
    if ((gt_touch.count == 0) || (index >= gt_touch.count))
    {
        *x = 0;
        *y = 0;
        return;
    }

    *x = gt_touch.points[index].x;
    *y = gt_touch.points[index].y;
}
