# P045VR04-IPS 双MCU屏幕转接板 — 开发说明

转接板: `H743_RGB_Adapter.pdf` (REV 0.1-DRAFT) —— 40pin宿主线 → RGB565 → 两路40pin屏座(二选一)。
面板: P045VR04-IPS (480×854, ST7701S, RGB565, 电容触摸 FT6236)。
参考实现: `ESP32-LCD/IDF/P045IVR04-IPS-CTP` (esp_lcd_st7701 + esp_lcd_panel_io_3wire_spi + FT6x36)。

## 1. 分工

| 角色 | 器件 | 职责 | 工程 |
|---|---|---|---|
| 宿主 | STM32H743(阿波罗) | LTDC 480×854@28MHz RGB565、FT6236触摸、背光、等待READY；精简演示例程(LOGO/文字/纯色/彩条/灰阶/触摸画板) | `stm32h743/` (Keil MDK, AC5) |
| 初始化 | PY32F002AW15S6TU | 3线SPI(9bit)发送ST7701S初始化表、面板复位、READY握手、TX日志 | `py32f002/P045VR04_Init/` (EIDE/GCC) |

PY32 只做屏幕SPI初始化, H743 只做RGB时序 + 触摸 + 背光 —— 与原理图 "04 - PY32 display initialization" 一致。

```mermaid
sequenceDiagram
    participant H as STM32H743
    participant P as PY32F002A
    participant L as 面板(ST7701S+FT6236)
    Note over H,P: 上电 (R16 0R: 宿主复位同时复位PY32)
    P->>L: READY=0, CS=1, SCL/SDA空闲低
    P->>L: 等电源稳定 → RST低10ms → 高, 等120ms
    P->>L: 3线SPI: MADCTL(0x36=00) / COLMOD(0x3A=50) / 43条初始化表(屏厂V1.1)
    P->>H: READY=1 (PA6→PG3)
    H->>L: LTDC 480×854@28MHz + 层/帧缓存配置(SDRAM)
    H->>P: 读PG3(≤1000ms)确认READY
    H->>L: 背光(PB5)打开 → 运行 lcd_demo 状态机
    H->>L: 软I2C(PH6/PI3)初始化FT6236, 扫描触摸
```

## 2. 面板与接口参数

| 项目 | 值 |
|---|---|
| 分辨率 | 480(行内像素) × 854(行数) |
| 像素时钟 | 28MHz (LTDC PLL3: M=25, N=280, R=10) |
| 水平时序 | HSW=10, HBP=30, HFP=30 (htotal=550) |
| 垂直时序 | VSW=4, VBP=15, VFP=12 (vtotal=885) |
| 刷新率 | ≈57.5Hz (28MHz / (550×885)) |
| 数据格式 | RGB565 (H743 用 R3~R7 / G2~G7 / B3~B7；面板 16bit 模式取 R0~R4/G0~G5/B0~B4，转接板需按此映射) |
| 3线SPI | SCL空闲低、上升沿采样、DC=0命令/DC=1数据、MSB first、≈500kHz |
| MADCTL / COLMOD | 0x00 (RGB顺序不镜像) / **0x50 (16bit, VIPF=0101)** — 面板按每通道低位脚取数(R4..R0=DB20..16, G5..G0=DB13..08, B4..B0=DB04..00)，因此转接板必须把 H743 的 R3..R7/G2..G7/B3..B7 对应接到面板 R0..R4/G0..G5/B0..B4(标准RGB565接线)；REV 0.1-DRAFT 的"高位对高位+低位接地"接法需用回 0x70(24bit) |
| 背光 | PB5 → U4(SY7200ABC) EN/PWM, 12kHz PWM, 0~100 对应 TIM3->CCR2 |

引脚对应(宿主 J1 ↔ 面板 ↔ PY32):

| 信号 | H743 | PY32 | 说明 |
|---|---|---|---|
| RGB565 | PH9~PH12,PG6 (R3~R7), PH13~PH15,PI0~PI2 (G2~G7), PG11,PI4~PI7 (B3~B7) | — | LTDC AF14, 经33R排阻 |
| PCLK/HSYNC/VSYNC/DE | PG7 / PI10 / PI9 / PF10 | — | LTDC AF14 |
| LCD_SCK / SDA / CS | — | PA0 / PA1 / PA2 | 3线SPI(各经100R) |
| LCD_RST | — | PA3 | 经100R + 10k上拉 |
| READY | PG3 (输入, 下拉) | PA6 (输出) | PY32初始化完成=高 |
| 背光 | PB5 (TIM3_CH2 PWM) | — | U4 EN/PWM |
| 触摸SCL/SDA | PH6 / PI3 (软件I2C) | — | 与工程 `ctiic` 一致 |
| 触摸INT/RST | PH7 / PI8 | — | 与工程 `ft5206` 一致 |
| 日志 | — | PA9 (USART1_TX) | 115200-8-N-1 |

## 3. STM32H743 工程(已精简为屏幕演示例程)

原综合测试例程已按 `stm32g0b1rc-P035M075-IPS-CTP` 的 `LCD_DEMO()` 风格精简：删除了全部无关代码
（`Middlewares/*` 约 30MB、`User/APP/*` 33 个应用、其余 33 个用不到的 `Drivers/BSP` 模块、uC-OS2 支持）。

| 目录/文件 | 说明 |
|---|---|
| `User/main.c` | 主流程: `sys_stm32_clock_init(400MHz)` → `delay_init` → `usart_init(115200)` → `sdram_init()` → `lcd_demo()` |
| `User/lcd_demo.c/h` | 演示状态机（与 `stm32g0b1rc-P035M075-IPS-CTP` 的 `LCD_DEMO()` 完全一致）：LOGO(图片) → 文字(`STM32 Display` 24白 / `Multi-Size Text` 16蓝 / `浦洋液晶` 32×32红) → 纯色(红绿蓝白黑, 各1s) → 彩条(8色等分) → 灰阶(24级) → 触摸画板(粗线半径2 + 右下角 60×30 灰底 `Clear` 按钮清屏)；常量同参考工程：`LOGO_DURATION 3000 / TEXT_DURATION 2000 / COLOR_FULL_INTERVAL 1000 / EFFECT_DURATION 3000 / BTN 60×30` |
| `User/pic.c/h` | LOGO 图片数据，与参考工程同一张图：260×238 **RGB888**(前8字节图片头)，由 `demo_show_picture()` 写入帧缓存 |
| `Drivers/BSP/LCD/ltdc.c/h` | ① `ltdc_panelid_read()` 强制返回 `LCD_P045VR04_ID`(转接板无ID电阻); ② 480×854 时序 + `ltdc_clk_set(280,25,10)`=28MHz; ③ `ltdc_init()` 末尾等待PY32 READY(PG3)并用它门控背光; ④ `LCD_PANEL_DEFAULT_DIR`=1(竖屏) |
| `Drivers/BSP/LCD/lcd.c/h` | ① RGB屏背光 `LCD_BL(lcd_ready_ok())`; ② 结尾方向用 `LCD_PANEL_DEFAULT_DIR`; ③ 新增汉字显示 `lcd_show_chinese()`(字库 `lcdfont.h`); ④ 保留 `LCD_COLOR_DIAG` 颜色诊断(默认关闭) |
| `Drivers/BSP/TOUCH/ft5206.c/h` | 重写为**独立**触摸驱动: 支持 FT5206/FT5426/FT6236/FT6x36，自带 `ft_touch` 结构(`down/count/x/y`)，坐标按 `lcddev.dir` 换算；不再依赖 `touch.c/tp_dev` |
| `Drivers/BSP/TOUCH/ctiic.c/h` | 软件模拟I2C(PH6=SCL, PI3=SDA)，与转接板一致(未改动) |
| `Drivers/BSP/SDRAM/*` | 外部SDRAM(帧缓存 0xC0000000)(未改动) |
| `Drivers/SYSTEM/*` | `sys`(时钟/GPIO)、`delay`、`usart`(printf)；`sys.h` 中 `SYS_SUPPORT_OS` 改为 **0**(去掉uC-OS2依赖) |
| `Projects/MDK-ARM/atk_h743.uvprojx` | Keil工程文件表已同步精简(13个源文件 + readme)，宏 `STM32H743xx`，输出 `Output/atk_h743.hex` |

已删除：`touch.c/gt9xxx.*`(GT/电阻触摸)、`24CXX/IIC`、`SAI`(无音频)、`Middlewares/*`、`User/APP/*`。
改动前的原文件备份在 `stm32h743/_bak/`。

工作方式要点:
- 开机方向由 `ltdc.h` 的 `LCD_PANEL_DEFAULT_DIR` 决定: **`1` = 竖屏(480×854, 不旋转, 默认)**, `0` = 横屏(854×480, 绘制旋转90°)；触摸换算自动跟随。
- 帧缓存 `ltdc_lcd_framebuf[1280][800]`(0xC0000000, 2MB) 足够 480×854×2=819KB。
- 背光在 `lcd_init()`/`ltdc_init()` 阶段受 READY 门控；需要调光时把 PB5 配成 TIM3_CH2 PWM 即可(`LCD_BL(1)` 是普通GPIO满亮)。

## 4. PY32 固件 (`py32f002/P045VR04_Init/`)

| 文件 | 说明 |
|---|---|
| `Src/main.c` | HSI 24MHz → 先拉低READY → GPIO/日志 → `panel_st7701_init()` → READY=1 |
| `Src/panel_st7701.c` | 3线SPI(9bit)软件时序(与 `esp_lcd_panel_io_3wire_spi` 等价) + 复位时序 + 43条ST7701S初始化表 |
| `Inc/panel_st7701.h` | 分辨率/时序/复位延时/SPI半周期参数 |
| `Src/py32f0xx_hal_msp.c` | USART1_TX = PA9(AF1) |
| `MDK-ARM/` | **Keil MDK 工程** `P045VR04_Init.uvprojx` + MDK 启动文件(与 stm32h743 工程同一套环境) |
| `EIDE/` | EIDE(VSCode插件)/GCC 工程: Makefile + `py32f002ax5.ld` + 启动文件 + 工程配置 |

初始化表来源与差异(**已采用屏厂 V1.1**, 与 `个人/嵌入式/屏幕/P045IVR04-IPS-CTP/ST7701S_ IVO4.5IPS(C045SWY2-0)_initialcode_V1.1.txt` **逐条一致**, 含全部延时):

| 项目 | 通用版(`4.5IVO+ST7701S RGB.txt`, 即网上多数ST7701S代码/ESP32例程) | **本工程(屏厂 V1.1)** |
|---|---|---|
| 开头 | 直接 `0x11`(Sleep Out)+120ms | 先 `0xFF`(0x13页)+`0xEF=0x08`, 全部配置完才发 `0x11` |
| BK0 `0xB0`(16B, 伽马) | `00 0A 13 0E 12 07 05 08 08 1F 07 15 13 E3 2A 11` | `05 0F 14 0E 12 08 05 09 08 22 07 16 14 25 28 09` |
| BK0 `0xB1`(16B, 伽马) | `00 0A 12 0E 12 07 04 07 07 1E 04 13 10 23 29 11` | `05 0D 14 0D 10 06 02 07 07 19 05 12 10 20 24 09` |
| BK1 `0xB1`/`0xB2`(VCOM/电源) | `1C` / `07` | `2A` / `87` |
| BK0 `0xEF` | 无 | `10 0D 04 08 3F 1F` |
| 电源段 `0xD0` 之后 | 无延时 | **100ms** 稳定延时 |
| 结尾 | 直接 `0x29` | `0x11`+120ms → 0x13页 `0xE8=00 0E` → `0xE8=00 0C`+10ms → `0xE8=00 00` → `0x29` |

本机附加的**板级**命令(屏厂表之前发送, 与面板型号无关, 换屏厂表也要保留):
`0xFF=77 01 00 00 00`(关闭Command2) → `0x36=0x00`(MADCTL, RGB顺序不镜像) → `0x3A=0x50`(**COLMOD=16bit/RGB565**, 面板按低位脚取数, 转接板须为标准RGB565接线)。

编译 —— Keil MDK(推荐, 与H743工程同一套环境):
```
打开 py32f002/P045VR04_Init/MDK-ARM/P045VR04_Init.uvprojx
目标 PY32F002Ax5_Project → Build  (输出 MDK-ARM/Output/P045VR04_Init.hex)
器件包: PY32F0xx_DFP(SDK已附带: PY32F0xx_Firmware_V1.5.0/Packs/MDK/Puya.PY32F0xx_DFP.1.2.6.pack, 双击安装)
工程: Device=PY32F002Ax5(Puya), ARMCC(AC5), C99, 宏 USE_HAL_DRIVER/PY32F002Ax5, IROM 20KB / IRAM 3KB
```
编译 —— EIDE / GCC(可选, 与MDK工程共用同一份 `Src`/`Inc`):
```
cd py32f002/P045VR04_Init/EIDE
make GCC_PATH=<gcc-arm-none-eabi>/bin
# 输出 Project/P045VR04_Init.elf/.hex/.bin
```
SWD下载口 J6: VTREF/GND/SWDIO/SWCLK/NRST/TX_LOG。

## 5. 验证情况

已验证:
- PY32 固件 `arm-none-eabi-gcc 10.2.1` **全量编译通过, 0 warning**; 占用 Flash 5540B/24KB, RAM 1336B/3KB。
- 从编译产物 ELF 中反读 `st7701_init_tbl`(34条, 命令/参数/延时)与表前3条固定命令, 与 ESP32 参考例程 `lcd_init_cmds[]` **逐条完全一致**。
- H743 精简后工程的 **13 个源文件全部用 `arm-none-eabi-gcc`(cortex-m7) 编译通过, 0 error**(`ltdc.c`/`lcd.c`/`lcd_ex.c`/`ctiic.c`/`ft5206.c`/`sdram.c`/`delay.c`/`sys.c`/`usart.c`/`main.c`/`lcd_demo.c`/`pic.c`；启动文件为 ARM 汇编，Keil 编译)。
  (注: `ltdc.c` 中 AC5 专有的 `__attribute__((at()))` 在GCC下不可用, 校验时用等价 `section` 属性的临时副本编译; 工程文件本身未改动该处。)
- H743 Keil 工程静态校验: XML 合法; 文件表 13 个源文件 + readme **全部存在**; 宏 `STM32H743xx`、器件 `STM32H743IITx`、AC5/C99、包含路径 4 条、输出 `Output/atk_h743.hex`。
  本机未安装 Keil/ARMCC, **未做 Keil 真实编译**。
- 3线SPI位序交叉验证: `st7701_spi_byte()` 的位序算法(DC位在前 + MSB first + 9bit)与 `esp_lcd_panel_io_3wire_spi` 参考算法逐位比对, dc∈{0,1} × data 0…255 共 512 组**全部一致**。
- Keil 工程静态校验(`MDK-ARM/P045VR04_Init.uvprojx`): XML 合法; 参与编译的 13 个源文件 + 1 个启动文件 + 4 个包含目录全部存在; 器件 PY32F002Ax5(Puya)、器件包 `Puya.PY32F0xx_DFP.1.2.6`、工具链 ARM-ADS(AC5)、C99、宏 `USE_HAL_DRIVER/PY32F002Ax5`、输出 `Output/P045VR04_Init.hex`、IROM 20KB/IRAM 3KB; MDK 启动文件与 GCC 启动文件的 20 个中断向量处理函数集合完全相同。
  本机未安装 Keil/ARMCC, **未做 Keil 真实编译** —— 需要在已安装 `PY32F0xx_DFP` 的 Keil 上 Build 一次确认。

需上板确认(无硬件无法验证):
- 实际显示方向/颜色/时序、触控坐标换算、背光门控与PY32握手时序。

## 6. 上板排错

| 现象 | 检查 |
|---|---|
| 背光不亮/黑屏 | 量 PG3(READY) 是否为高; PY32 的PA9日志(115200)是否输出 `panel init done, READY=1`; 串口会打印 `LCD READY(PG3):0/1` |
| 花屏/抖动/闪 | 像素时钟与时序(当前 28MHz / HSW10 HBP30 HFP30 / VSW4 VBP15 VFP12); 降频可试 24MHz(`ltdc_clk_set(240,25,10)`, 同时把 `sai.c` 的 `ltdc_clk_table` 里 480\|854 那行的 MHz 改成 24); 检查FFC与33R排阻 |
| 纯色正常但灰度/图片偏色 | **先查 COLMOD**：当前固件用 `0x50`(16bit/VIPF=0101)，面板会去采每通道的**低位脚**(R4..R0=DB20..16 等)，转接板必须把 H743 的 R3..R7/G2..G7/B3..B7 接到面板 R0..R4/G0..G5/B0..B4。若用 REV 0.1-DRAFT 的"高位对高位、低位接地"接法，面板采到的是接地脚 ⇒ 纯色只是变暗/偏色不明显，而灰度、图片颜色全乱，此时应改回 `0x70`(24bit/VIPF=0111)。改 `panel_st7701.c` 的 `st7701_colmod[]` 后重烧 PY32 即可。仍异常再跑颜色诊断(`lcd.h` 的 `LCD_COLOR_DIAG`)或数据位测试(`lcd_demo.c` 的 `LCD_BIT_TEST`) |
| 纯色正常但中性灰偏红/偏青(白平衡) | 我们的灰度是严格 R=G=B(量化到 5/6/5bit 后理论上略偏绿而非偏红)，所以偏色来自面板 gamma/VCOM/个体差异。**已采用屏厂 V1.1 初始化表**(见 §4，BK0 `0xB0/0xB1` 伽马 + BK1 `0xB1/B2` VCOM 全部换成该型号的值) —— 若仍有残留偏色，用 `ltdc.h` 的 `LTDC_WB_R_PCT`(红色增益%, 默认100)微调：偏红往小调(96/94…)、偏青往大调；作用于画点与填充(含逐点绘制的图片)，对 DMA2D 整块搬运无效(本 demo 未用到) |
| 图像上下/左右反 | PY32 初始化表首部 `0x36`(MADCTL): 上下反=`0x80`(MY), 左右反=`0x40`(MX), 都反=`0xC0` |
| 触摸X/Y反或轴交换 | 改 `ft5206.c` 中 `LCD_P045VR04_ID` 分支的 dir=1(直通)分支: 交换 `buf[0..1]`/`buf[2..3]` 或对 `x`/`y` 取 `(pheight-1-...)` |
| 颜色红蓝反 | PY32 初始化表首部 `0x36` 由 `0x00` 改 `0x08`(BGR) |
| PY32未烧写/损坏 | H743 等READY 1s后不开背光, 串口打印 `LCD READY(PG3):0` |

## 7. SPI/复位引脚确认(这几款屏的SPI脚位置不固定)

转接板侧是固定的：PY32 `PA0=SCL`(R8 100R)、`PA1=SDA`(R9)、`PA2=CS`(R10)、`PA3=RESET`(R11, 10k上拉R13)；
**屏座只把这 4 个网络引到第 1~4 脚**，其余脚都是 RGB/GND/VCC/背光：

| 座脚 | J2(屏A) | J7(屏B) | 座脚 | 两座相同 |
|---|---|---|---|---|
| 1 / 2 | SDA / SCL | SDA / SCL | 13~20 | B7…B0 |
| 3 / 4 | RESET / CS | CS / RESET | 21~29 | G7…R7 |
| 5 / 6 | GND / NC | GND / GND | 30~36 | R6…R0 |
| 7~11 | DE/VSYNC/HSYNC/(NC或VCC)/PCLK | 同 | 37/38/39/40 | VCC / GND / LEDA / LEDK |

所以：**面板的 SPI/复位脚如果不在它的 1~4 脚**（例如在 35~40 脚，如 35=NC、36=GND、37=RESET、38=SDA、39=SCL、40=CS 的那一款），
直插会把屏的 RESET 顶到座的 37 脚 = **VCC**、SDA→38=GND、SCL→39=LEDA、CS→40=LEDK —— 这种必须飞线（把屏的 4 个信号接到 R8~R11 的 PY32 侧），固件救不了。

每块屏的确认流程（断电、不插屏，万用表通断档）：
1. 量屏的 SCL/SDA/CS/RESET 分别通到 PY32 的 PA0~PA3 的哪一个；
2. 在 `py32f002/.../Inc/main.h` 选映射后重编：**默认 = `PANEL_MAP_P045VR04`（本屏直插 J2 实测：屏SCL=PA0、屏SDA=PA3、屏CS=PA1、屏RESET=PA2）**；其他屏用 `PANEL_MAP_STD`（与网络名 1:1）或 `PANEL_MAP_CUSTOM`（任意置换，填 4 行）；也可 `-DPANEL_MAP=x` 从命令行覆盖，一次出多份固件；
3. 复核屏的 RESET 没有接到 3.3V/GND。

| 实测结果 | 处理 |
|---|---|
| 4 个信号都在 PA0~PA3（顺序不同） | 只改固件：选/填 `PANEL_MAP`（3 种映射均已编译 + `_Static_assert` 校验引脚值） |
| 有信号落到 VCC/GND/LEDA/LEDK/RGB | 必须改硬件（飞线），固件无法补救 |

## 8. 更换其它面板

1. `py32f002/.../Src/panel_st7701.c`: 换厂家初始化表 + `Inc/panel_st7701.h` 分辨率/时序;
2. `py32f002/.../Inc/main.h`: 选 `PANEL_MAP`(见第7节);
3. `stm32h743/Drivers/BSP/LCD/ltdc.c`/`ltdc.h`: 换 `LCD_PANEL_FORCE_ID` 与对应的时序块、像素时钟;
4. 转接板两路屏座(J2/J7)引脚家族不同, 面板插错座会导致RST/CS互换(硬件层面, 固件不区分)。
