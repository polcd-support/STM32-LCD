项目说明
================================================================================
项目名称 : P023B029-IPS 屏幕初始化(SPI初始化固件)
芯片型号 : PY32F002AW15S6TU (SOP16, Cortex-M0+, 24MHz, 20KB Flash / 3KB RAM)
适用硬件 : H743_RGB_Adapter 转接板 (原理图 04 - PY32 display initialization)
面板型号 : P023B029-IPS (480x360, ST7701S, 3线SPI初始化 + RGB565显示)

--------------------------------------------------------------------------------
一、本工程做什么
--------------------------------------------------------------------------------
H743只负责RGB接口时序(LTDC), 屏幕内部的ST7701S寄存器必须由本芯片通过3线SPI
(9bit: 1bit DC + 8bit 数据)在上电后配置。固件流程(对应原理图"FIRMWARE SEQUENCE"):

  1. READY=0; CS=1; SCL/SDA为3线SPI空闲电平(低);
  2. 等待电源稳定(PANEL_POWER_ON_MS), 复位面板(RST低10ms -> 高, 等120ms);
  3. 发送3条固定前导命令(0xFF关闭Command2 / 0x36 MADCTL=00 / 0x3A COLMOD=50),
     再发送43条P023B029初始化表(与ESP32参考例程逐条一致, 每条后按表等待);
  4. 所有延时结束后 READY=1;
  5. H743的LTDC初始化时等待PG3(READY)为高, 之后才允许打开背光.

当前状态会通过日志串口输出: USART1_TX = PA9, 115200-8-N-1.

--------------------------------------------------------------------------------
二、引脚分配(PA13/PA14保留给SWD)
--------------------------------------------------------------------------------
  PA0  LCD_SCK   3线SPI时钟   (经R8  100R)
  PA1  LCD_SDA   3线SPI数据   (经R9  100R)
  PA2  LCD_CS    3线SPI片选   (经R10 100R)
  PA3  LCD_RST   面板复位      (经R11 100R, 上拉R13 10k)
  PA6  READY     输出给H743(PG3), 初始化完成前为低电平
  PA9  TX_LOG    调试日志(USART1_TX)
  PA13/PA14      SWDIO/SWCLK

--------------------------------------------------------------------------------
三、目录结构
--------------------------------------------------------------------------------
  Inc/            头文件(main.h = 引脚定义/接口, panel_st7701.h = 面板参数)
  Src/main.c      主流程: 时钟(HSI 24MHz) -> GPIO -> 日志 -> 面板初始化 -> READY=1
  Src/panel_st7701.c  ST7701S初始化表 + 3线SPI软件时序 + 面板复位
  Src/py32f0xx_hal_msp.c  HAL引脚配置(USART1_TX=PA9)
  MDK-ARM/        Keil MDK工程(P023B029_Init.uvprojx) + MDK启动文件
  EIDE/           EIDE(VSCode插件)工程: Makefile + 链接脚本 + 启动文件 + 工程配置
                  (与MDK工程共用同一份 Src/Inc 源码, 仅启动文件/工具链不同)

--------------------------------------------------------------------------------
四、编译与下载
--------------------------------------------------------------------------------
1) Keil MDK(推荐, 与 stm32h743 工程同一套环境):
   打开 MDK-ARM/P023B029_Init.uvprojx -> 目标 PY32F002Ax5_Project -> Build / Download
   输出: MDK-ARM/Output/P023B029_Init.hex(.axf)
   器件支持包: PY32F0xx_DFP, SDK内已附带(双击安装):
     PY32F0xx_Firmware_V1.5.0/Packs/MDK/Puya.PY32F0xx_DFP.1.2.6.pack
   工程配置: Device=PY32F002Ax5(Puya), ARMCC(AC5), C99, 宏 USE_HAL_DRIVER/PY32F002Ax5,
   包含路径 ..\Inc + SDK的CMSIS/HAL头文件, 启动文件 MDK-ARM/startup_py32f002xx.s,
   IROM 0x08000000(20KB) / IRAM 0x20000000(3KB)。

2) EIDE / GCC(可选, 与MDK工程共用同一份源码):
     cd EIDE
     make GCC_PATH=<gcc-arm-none-eabi的bin目录>
   生成 EIDE/Project/P023B029_Init.elf/.hex/.bin

3) SWD下载: J6(2.54mm) VTREF/GND/SWDIO/SWCLK/NRST/TX_LOG, 对应PY_SWDIO/PY_SWCLK/PY_NRST.

--------------------------------------------------------------------------------
五、面板参数(H743 LTDC必须一致, 见 stm32h743/Drivers/BSP/LCD/ltdc.c)
--------------------------------------------------------------------------------
  分辨率      : 480(行内像素) x 360(行数)
  像素时钟    : 16MHz (PLL3: N=320, M=25, R=20)
  水平: HSW=4,  HBP=26, HFP=24   (htotal=534)
  垂直: VSW=2,  VBP=28, VFP=12   (vtotal=402, 刷新约74.5Hz)
  MADCTL      : 0x00 (RGB顺序, 不镜像)
  COLMOD      : 0x50 (16bit/RGB565接口格式, VIPF=0101)
                面板按每通道低位脚取数(R4..R0=DB20..16, G5..G0=DB13..08, B4..B0=DB04..00),
                所以转接板必须把H743的R3..R7/G2..G7/B3..B7对应接到面板
                R0..R4/G0..G5/B0..B4(标准RGB565接线);
                若用"高位对高位"接线的REV 0.1-DRAFT转接板(面板低位脚接地),
                需改回0x70(24bit/RGB888), 否则灰度/图片颜色会错乱.
  3线SPI      : SCL空闲低, 上升沿采样, DC=0命令/DC=1数据, MSB first, ~500kHz
                (与ESP32 esp_lcd_panel_io_3wire_spi 配置一致)

--------------------------------------------------------------------------------
六、P023B029-IPS 接线(重要: 不能直插J2/J7)
--------------------------------------------------------------------------------
转接板上PY32是固定的(原理图04_PY32_Init): PA0=SCL(R8 100R), PA1=SDA(R9 100R),
PA2=CS(R10 100R), PA3=RESET(R11 100R, 10k上拉R13); 屏座J2/J7只把这4个网络
引到第1~4脚(其余脚是RGB/GND/VCC/背光).

P023B029-IPS 的40pin定义(与参考例程引脚一致, 属"屏幕模组接线说明"那一族):
  1 LEDK / 2 LEDA / 3 GND / 4 VCC / 5..28 RGB / 29 GND / 30 PCLK /
  31 NC或VCC / 32 HSYNC / 33 VSYNC / 34 DE / 35 NC / 36 GND /
  37 CS / 38 RESET / 39 SCL / 40 SDA

转接板J2/J7的第37~40脚是 VCC/GND/LEDA/LEDK, 所以P023B029 **不能直插**:
直插会把屏的CS/RESET/SCL/SDA接到电源/背光网络, 甚至损坏面板.
必须飞线: 把屏的 CS/RESET/SCL/SDA 分别接到 R8~R11 的 PY32侧
(即网络 SCL/SDA/CS/RST), 此时固件用默认的 PANEL_MAP_STD.

上板前务必断电用万用表通断实测"屏FPC焊盘 -> PY32的PA0~PA3", 再在 Inc/main.h 选映射:
  PANEL_MAP_STD       网络名1:1: PA0=SCL, PA1=SDA, PA2=CS, PA3=RESET  ←默认
  PANEL_MAP_P045VR04  旧屏P045VR04直插J2的实测映射(仅兼容旧屏)
  PANEL_MAP_CUSTOM    任意置换, 自己填 PANEL_CUSTOM_SCL/SDA/CS/RST 四行
(也可在编译命令里加 -DPANEL_MAP=x 覆盖)

--------------------------------------------------------------------------------
七、更换其它面板
--------------------------------------------------------------------------------
  1. panel_st7701.c 中的初始化表(按厂家提供的初始化码);
  2. panel_st7701.h 中的分辨率/时序参数;
  3. Inc/main.h 中的 PANEL_MAP(SPI/复位引脚映射, 见第六节);
  4. stm32h743 工程中 ltdc.c/ltdc.h 的面板ID与时序(分辨率不同时).
