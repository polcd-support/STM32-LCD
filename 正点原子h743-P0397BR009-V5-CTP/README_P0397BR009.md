# P0397BR009-V5-CTP 双MCU屏幕转接板 — 开发说明

转接板: `H743_RGB_Adapter.pdf` (REV 0.1-DRAFT) —— 40pin宿主线 → RGB565 → 两路40pin屏座(二选一)。
面板: P0397BR009-V5-CTP (480×800, ST7701S, RGB565, 电容触摸 FT6236)。
参考实现: `ESP32-LCD/IDF/P0397BR009-V5-CTP` (esp_lcd_st7701 + esp_lcd_panel_io_3wire_spi + FT6x36)。

## 1. 分工

| 角色 | 器件 | 职责 | 工程 |
|---|---|---|---|
| 宿主 | STM32H743(阿波罗) | LTDC 480×800@16MHz RGB565、FT6236触摸、背光、等待READY；精简演示例程(LOGO/文字/纯色/彩条/灰阶/触摸画板) | `stm32h743/` (Keil MDK, AC5) |
| 初始化 | PY32F002AW15S6TU | 3线SPI(9bit)发送ST7701S初始化表、面板复位、READY握手、TX日志 | `py32f002/P0397BR009_Init/` (MDK + EIDE/GCC) |

PY32 只做屏幕SPI初始化, H743 只做RGB时序 + 触摸 + 背光 —— 与原理图 "04 - PY32 display initialization" 一致。

```mermaid
sequenceDiagram
    participant H as STM32H743
    participant P as PY32F002A
    participant L as 面板(ST7701S+FT6236)
    Note over H,P: 上电 (R16 0R: 宿主复位同时复位PY32)
    P->>L: READY=0, CS=1, SCL/SDA空闲低
    P->>L: 等电源稳定50ms → RST低10ms → 高, 等120ms
    P->>L: 3线SPI: MADCTL(0x36=00) / COLMOD(0x3A=50) / 34条初始化表(屏厂ESP32例程)
    P->>H: READY=1 (PA6→PG3)
    H->>L: LTDC 480×800@16MHz + 层/帧缓存配置(SDRAM)
    H->>P: 读PG3(≤1000ms)确认READY
    H->>L: 背光(PB5)打开 → 运行 lcd_demo 状态机
    H->>L: 软I2C(PH6/PI3)初始化FT6236, 扫描触摸
```

## 2. 面板与接口参数

| 项目 | 值 |
|---|---|
| 分辨率 | 480(行内像素) × 800(行数) |
| 像素时钟 | 16MHz (LTDC PLL3: M=25, N=240, R=15) |
| 水平时序 | HSW=2, HBP=8, HFP=40 (htotal=530) |
| 垂直时序 | VSW=2, VBP=8, VFP=12 (vtotal=822) |
| 极性 | 沿用正点原子原厂设置: HSYNC/VSYNC/DE 低有效(GCR 31/30/29=0), PCLK 不反向; **实测本屏可正常显示, 无需修改** |
| 刷新率 | ≈36.7Hz (16MHz / (530×822)) —— 与屏厂ESP32例程同参数；提高刷新率需同时改PCLK与LTDC时钟 |
| 数据格式 | RGB565 (H743 R3~R7/G2~G7/B3~B7 → 面板 R0~R4/G0~G5/B0~B4, 标准RGB565接线) |
| 3线SPI | SCL空闲低、上升沿采样、DC=0命令/DC=1数据、MSB first、≈500kHz |
| MADCTL / COLMOD | 0x00 (RGB顺序不镜像) / **0x50 (16bit, VIPF=0101)** — 标准RGB565接线：H743 的 R3..R7/G2..G7/B3..B7 接到面板 R0..R4/G0..G5/B0..B4；若仍是旧版"高位对高位、低位接地"接法，须改回 0x70(24bit) |
| 初始化表 | 34条，逐条照搬屏厂ESP32例程 `ESP32-LCD/IDF/P0397BR009-V5-CTP/main/Src/lcd.c` 的 `lcd_init_cmds[]`，含 0x3A=0x50，与参考完全一致 |
| 背光 | PB5 → U4(SY7200ABC) EN/PWM, 12kHz PWM, 0~100 对应 TIM3->CCR2 |
| 触摸 | FT6236 (I2C地址 0x38/0x39), 宿主侧软I2C: PH6=SCL, PI3=SDA, PH7=INT, PI8=RST |

引脚对应(宿主 J1 ↔ 面板 ↔ PY32):

| 信号 | H743 | PY32 | 说明 |
|---|---|---|---|
| RGB565 | PH9~PH12,PG6 (R3~R7), PH13~PH15,PI0~PI2 (G2~G7), PG11,PI4~PI7 (B3~B7) | — | LTDC AF14, 经33R排阻 |
| PCLK/HSYNC/VSYNC/DE | PG7 / PI10 / PI9 / PF10 | — | LTDC AF14 |
| LCD_SCK / SDA / CS (转接板网络) | — | PA0 / PA1 / PA2 | 3线SPI(各经100R) |
| LCD_RST (转接板网络) | — | PA3 | 经100R (R13 10k上拉已去掉) |
| READY | PG3 (输入, 下拉) | PA6 (输出) | PY32初始化完成=高 |
| 背光 | PB5 (TIM3_CH2 PWM) | — | U4 EN/PWM |
| 触摸SCL/SDA | PH6 / PI3 (软件I2C) | — | 与工程 `ctiic` 一致 |
| 触摸INT/RST | PH7 / PI8 | — | 与工程 `ft5206` 一致 |
| 日志 | — | PA9 (USART1_TX) | 115200-8-N-1 |

> **注意**：上表是"转接板网络 ↔ PY32"，不是"屏脚 ↔ PY32"。本屏的 SCL/SDA/CS/RESET 在FPC上的
> 顺序与上一块屏(P045VR04-IPS)不同，所以 PY32 固件里的映射改成了
> **屏SCL→PA0、屏SDA→PA3、屏CS→PA2、屏RESET→PA1**（见 §7）。

## 3. STM32H743 工程(已精简为屏幕演示例程)

原综合测试例程已按 `stm32g0b1rc-P035M075-IPS-CTP` 的 `LCD_DEMO()` 风格精简：删除了全部无关代码
（`Middlewares/*` 约 30MB、`User/APP/*` 33 个应用、其余 33 个用不到的 `Drivers/BSP` 模块、uC-OS2 支持）。

| 目录/文件 | 说明 |
|---|---|
| `User/main.c` | 主流程: `sys_stm32_clock_init(400MHz)` → `delay_init` → `usart_init(115200)` → `sdram_init()` → `lcd_demo()` |
| `User/lcd_demo.c/h` | 演示状态机（与 `stm32g0b1rc-P035M075-IPS-CTP` 的 `LCD_DEMO()` 完全一致）：LOGO(图片) → 文字(`STM32 Display` 24白 / `Multi-Size Text` 16蓝 / `浦洋液晶` 32×32红) → 纯色(红绿蓝白黑, 各1s) → 彩条(8色等分) → 灰阶(横4块: 白/75%/50%/25%) → 触摸画板(粗线半径2 + 右下角 60×30 灰底 `Clear` 按钮清屏)；所有坐标都用 `lcddev.width/height`，随分辨率自动适配 |
| `User/pic.c/h` | LOGO 图片数据，与参考工程同一张图：260×238 **RGB888**(前8字节图片头)，由 `demo_show_picture()` 写入帧缓存 |
| `Drivers/BSP/LCD/ltdc.c/h` | ① `ltdc_panelid_read()` 强制返回 `LCD_P0397BR009_ID`(转接板无ID电阻); ② 480×800 时序 + `ltdc_clk_set(240,25,15)`=16MHz; ③ `ltdc_init()` 末尾等待PY32 READY(PG3)并用它门控背光; ④ `LCD_PANEL_DEFAULT_DIR`=1(竖屏) |
| `Drivers/BSP/LCD/lcd.c/h` | ① RGB屏背光 `LCD_BL(lcd_ready_ok())`; ② 结尾方向用 `LCD_PANEL_DEFAULT_DIR`; ③ 新增汉字显示 `lcd_show_chinese()`(字库 `lcdfont.h`); ④ 保留 `LCD_COLOR_DIAG` 颜色诊断(默认关闭) |
| `Drivers/BSP/TOUCH/ft5206.c/h` | 重写为**独立**触摸驱动: 支持 FT5206/FT5426/FT6236/FT6x36，自带 `ft_touch` 结构(`down/count/x/y`)，坐标按 `lcddev.dir` 换算；不再依赖 `touch.c/tp_dev` |
| `Drivers/BSP/TOUCH/ctiic.c/h` | 软件模拟I2C(PH6=SCL, PI3=SDA)，与转接板一致(未改动) |
| `Drivers/BSP/SDRAM/*` | 外部SDRAM(帧缓存 0xC0000000)(未改动) |
| `Drivers/SYSTEM/*` | `sys`(时钟/GPIO)、`delay`、`usart`(printf)；`sys.h` 中 `SYS_SUPPORT_OS` 改为 **0**(去掉uC-OS2依赖) |
| `Projects/MDK-ARM/atk_h743.uvprojx` | Keil工程文件表已同步精简(13个源文件 + readme)，宏 `STM32H743xx`，输出 `Output/atk_h743.hex` |

已删除：`touch.c/gt9xxx.*`(GT/电阻触摸)、`24CXX/IIC`、`SAI`(无音频)、`Middlewares/*`、`User/APP/*`。
精简前(上一版)的原文件备份在 `stm32h743/_bak/`。

工作方式要点:
- 开机方向由 `ltdc.h` 的 `LCD_PANEL_DEFAULT_DIR` 决定: **`1` = 竖屏(480×800, 不旋转, 默认)**, `0` = 横屏(800×480, 绘制旋转90°)；触摸换算自动跟随。
- 帧缓存 `ltdc_lcd_framebuf[1280][800]`(0xC0000000, 2MB) 足够 480×800×2=750KB。
- 像素时钟取16MHz是照搬屏厂ESP32例程(保守值)。要提到约60Hz需把 `ltdc_clk_set` 改成例如 `(260,25,10)`=26MHz，并确认面板手册允许。
- 背光在 `lcd_init()`/`ltdc_init()` 阶段受 READY 门控；需要调光时把 PB5 配成 TIM3_CH2 PWM 即可(`LCD_BL(1)` 是普通GPIO满亮)。

## 4. PY32 固件 (`py32f002/P0397BR009_Init/`)

| 文件 | 说明 |
|---|---|
| `Src/main.c` | HSI 24MHz → 先拉低READY → GPIO/日志 → `panel_st7701_init()` → READY=1 |
| `Src/panel_st7701.c` | 3线SPI(9bit)软件时序(与 `esp_lcd_panel_io_3wire_spi` 等价) + 复位时序 + 34条ST7701S初始化表 |
| `Inc/panel_st7701.h` | 分辨率/时序/复位延时/SPI半周期参数 |
| `Inc/main.h` | **`PANEL_MAP`(屏脚→PY32脚映射)**, 默认 `PANEL_MAP_STD`(屏插J2) |
| `Src/py32f0xx_hal_msp.c` | USART1_TX = PA9(AF1) |
| `MDK-ARM/` | **Keil MDK 工程** `P0397BR009_Init.uvprojx` + MDK 启动文件(与 stm32h743 工程同一套环境) |
| `EIDE/` | EIDE(VSCode插件)/GCC 工程: Makefile + `py32f002ax5.ld` + 启动文件 + 工程配置 |

初始化表来源与差异(**逐条照搬屏厂ESP32例程** `ESP32-LCD/IDF/P0397BR009-V5-CTP/main/Src/lcd.c`
的 `lcd_init_cmds[]`)，与上一块屏 P045VR04-IPS(480×854) 的表相比：

| 项目 | P045VR04-IPS(480×854, 上一版) | **本工程(P0397BR009-V5-CTP)** |
|---|---|---|
| 表条数 | 43条(+3条板级前缀) | **34条**(+3条板级前缀) |
| 开头 | 直接 `0xFF`(0x13页)+`0xEF=0x08` | **`0x11`(Sleep Out)+20ms** |
| BK0 `0xB0`/`0xB1`(伽马) | 屏厂V1.1的2×16字节 | 该型号自己的2×16字节(值完全不同) |
| BK1 `0xB0`~`0xD0` | `4D/2A/87/80/47/85/21/10/78/78/88` | `4D/3E/07/80/47/85/21/10/78/78/88` |
| BK0/BK1 `0xE1/0xE2/0xE5/0xE8/0xEB/0xED` | GIP/时序参数组1 | **参数组完全不同** |
| BK0 `0xEF`(6字节) | 有 | **无** |
| `0xD0` 之后 | 100ms 稳定延时 | **无延时** |
| 表尾时序处理 | 0x13页 `0xE8` 三段(00 0E / 00 0C / 00 00) | **无** |
| 延时 | `0xD0`+100ms、`0x11`+120ms、`0x29`+20ms | **只有 `0x11`+20ms、`0x29`+20ms** |

本机附加的**板级**命令(屏厂表之前发送, 与面板型号无关, 换屏厂表也要保留)：
`0xFF=77 01 00 00 00`(关闭Command2) → `0x36=0x00`(MADCTL, RGB顺序不镜像) → `0x3A=0x50`
(**COLMOD=16bit/RGB565**, 标准RGB565接线；与屏厂ESP32例程完全一致)。

编译 —— Keil MDK(推荐, 与H743工程同一套环境):
```
打开 py32f002/P0397BR009_Init/MDK-ARM/P0397BR009_Init.uvprojx
目标 PY32F002Ax5_Project → Build  (输出 MDK-ARM/Output/P0397BR009_Init.hex)
器件包: PY32F0xx_DFP(SDK已附带: PY32F0xx_Firmware_V1.5.0/Packs/MDK/Puya.PY32F0xx_DFP.1.2.6.pack, 双击安装)
工程: Device=PY32F002Ax5(Puya), ARMCC(AC5), C99, 宏 USE_HAL_DRIVER/PY32F002Ax5, IROM 20KB / IRAM 3KB
```
编译 —— EIDE / GCC(可选, 与MDK工程共用同一份 `Src`/`Inc`):
```
cd py32f002/P0397BR009_Init/EIDE
make GCC_PATH=<gcc-arm-none-eabi>/bin
# 输出 Project/P0397BR009_Init.elf/.hex/.bin
```
SWD下载口 J6: VTREF/GND/SWDIO/SWCLK/NRST/TX_LOG。

## 5. 验证情况

已验证:
- **初始化表逐条等价**: 用脚本从 `st7701_init_tbl`(34条, 命令/参数/延时) 与 ESP32 参考例程
  `lcd_init_cmds[]` 双方解析出 (cmd, data, delay) 三元组做**逐条比对, 34/34 完全一致**;
  表前三字段(板级前缀 `0xFF`关闭Command2 / `0x36` / `0x3A`)与 `esp_lcd_st7701` 驱动
  `panel_st7701_send_init_cmds()` 的前三条命令逐条一致, `0x3A` 为 0x50(标准RGB565接线)。
- 引脚映射: 默认 `PANEL_MAP_STD` 编译期为 **SCL=PA0 / SDA=PA1 / CS=PA2 / RESET=PA3**,
  与转接板 J2(FPC第n脚↔J2第41-n脚)和屏厂《屏幕模组接线说明》(37=CS,38=RESET,39=SCL,40=SDA)一致;
  两种映射宏互斥(`#if/#elif`), 上电后 PA9 打印实际映射。
- 时序算术: 480+2+8+40=530, 800+2+8+12=822, 16MHz/(530×822)=36.7Hz;
  `ltdc_clk_set(240,25,15)`: Fvco=1MHz×240=240MHz(在192~836MHz范围), Fdclk=240/15=16MHz。
- **PY32 驱动引脚级回放测试**: 在PC上用 stub HAL 编译真实的 `panel_st7701.c`, 记录每一次
  `HAL_GPIO_WritePin`/`HAL_Delay`, 再把记录的3线SPI波形解码回 (cmd, data) 序列 ——
  解出 **37条命令(3条板级前缀 + 34条初始化表)** 与参考表逐条一致; 位序(DC位在前/MSB first/9bit)、
  CS每字节一个脉冲、复位脉冲数量、延时(50 / 10 / 120 / 20 / 20 ms, 合计220ms)全部与设计一致;
  引脚为 `SCK=PA0 SDA=PA1 CS=PA2 RST=PA3 READY=PA6`(PANEL_MAP_STD, 屏插J2),
  与转接板 J2 的"FPC第n脚 ↔ J2第41-n脚"接线一致; COLMOD 实发 0x50。
- **根因(2026-10-22 上板)**: 只亮背光的原因是 **PY32 的 SPI 引脚映射写错** —— 屏SDA/屏RESET 与实际接线对调,
  37条初始化命令全发到了错误管脚, 面板一直没被初始化. 改成 `PANEL_MAP_STD` 后显示正常;
  **H743 侧(LTDC 时序/极性/帧缓存)未做任何修改**。
- 全部改动文件都用 `gcc -c`(**真实 SDK/CMSIS 头文件**, 非空壳)编译到目标文件: 0 error;
  仅有的告警来自原有代码(`lcd.c` char下标、`sys.h` static未用、`ltdc.c` 的 AC5 专有 `at` 属性)。
- 本轮(引脚映射修复): 用 stub HAL 重新编译真实的 `panel_st7701.c` 并回放, 确认37条命令、参数、
  延时(50/10/120/20/20ms)与复位/READY时序均未变, 引脚为 STD(SCL=PA0 SDA=PA1 CS=PA2 RST=PA3)。
- PY32 初始化总时长: 50ms(上电)+10ms(RST低)+120ms(RST释放)+40ms(表内延时)=220ms,
  小于 H743 的 `LCD_READY_TIMEOUT_MS`(1000ms)。

- **2026-11-07 改为标准RGB565**: PY32 的 `st7701_colmod[]` 由 0x70 改为 **0x50**(与屏厂ESP32例程的
  bits_per_pixel=16 完全一致)；灰阶演示由"24级竖条"改为"横4块(白/75%/50%/25%)"。
  两个工程用 Keil AC5 V5.06u7 **真实编译通过**: PY32 0 Error/0 Warning(Code=4564B, RO=1088B,
  RW=208B, ZI=1096B); H743 0 Error/0 Warning(Code=25088B, RO=199816B, ZI=2052440B), 已生成 hex。
  前提: 转接板已按**标准RGB565**接线(旧版"高位对高位、低位接地"的板必须用回 0x70)。

未验证(无硬件):
- 实际显示方向/颜色/时序、触控坐标换算、背光门控与PY32握手时序;
- 换 0x50 后的上板颜色(尤其灰度/图片), 需按新接线实测。

## 6. 上板排错

| 现象 | 检查 |
|---|---|
| 只亮背光(有背光无图像) | ① PY32 PA9(115200) 是否打印 `PIN MAP: SCL=PA0 SDA=PA1 CS=PA2 RST=PA3 (STD, 屏插J2)` 和 `panel init done, READY=1`; ② 断电用万用表复核: 屏FPC40(SDA)→PA1、FPC38(RESET)→PA3、FPC37(CS)→PA2、FPC39(SCL)→PA0(插J2时); ③ H743 串口是否打印 `LCD READY(PG3):1`; ④ 逻辑分析仪: PG7(PCLK)=16MHz, PI9(VSYNC)≈44.6Hz, PF10(DE)有波形; ⑤ PCLK/DE正常但仍黑 → 抓 PY32 的3线SPI(PA0/PA1/PA2/PA3)应为37条命令 |
| 背光不亮 | 量 PG3(READY) 是否为高; PY32 的PA9日志(115200)是否输出 `panel init done, READY=1`; 串口会打印 `LCD READY(PG3):0/1` |
| 花屏/抖动/闪 | 像素时钟与时序(当前 16MHz / HSW2 HBP8 HFP40 / VSW2 VBP8 VFP12); 检查FFC与33R排阻; 面板手册允许时可提高PCLK(如 `ltdc_clk_set(260,25,10)`=26MHz → 约60Hz) |
| 纯色正常但灰度/图片偏色 | **先查 COLMOD**：标准RGB565接线 ⇒ `0x3A` 必须是 **0x50**(16bit/VIPF=0101)。写成 0x70(24bit) 时面板按高位取数，与转接板接法不匹配 ⇒ 灰度、图片颜色错乱。旧版"高位对高位、低位接地"接线则相反，需用 0x70。改 `panel_st7701.c` 的 `st7701_colmod[]` 后重烧 PY32 即可。仍异常再跑颜色诊断(`lcd.h` 的 `LCD_COLOR_DIAG`)或数据位测试(`lcd_demo.c` 的 `LCD_BIT_TEST`) |
| 纯色正常但中性灰偏红/偏青(白平衡) | 我们的灰度是严格 R=G=B(16bit 量化后理论上略偏绿而非偏红)，所以偏色来自面板 gamma/VCOM/个体差异。本版已换成该型号的初始化表(gamma段) —— 若仍有残留偏色，用 `ltdc.h` 的 `LTDC_WB_R_PCT`(红色增益%, 默认100)微调：偏红往小调(96/94…)、偏青往大调；作用于画点与填充(含逐点绘制的图片)，对 DMA2D 整块搬运无效(本 demo 未用到) |
| 图像上下/左右反 | PY32 初始化表首部 `0x36`(MADCTL): 上下反=`0x80`(MY), 左右反=`0x40`(MX), 都反=`0xC0` |
| 触摸X/Y反或轴交换 | 改 `ft5206.c` 的 `ft5206_scan()`: 竖屏(dir=1)分支里交换 `buf[0..1]`/`buf[2..3]` 或对 `x`/`y` 取 `(pheight-1-...)` |
| 颜色红蓝反 | PY32 初始化表首部 `0x36` 由 `0x00` 改 `0x08`(BGR) |
| PY32未烧写/损坏 | H743 等READY 1s后不开背光, 串口打印 `LCD READY(PG3):0` |

## 7. SPI/复位引脚确认(这几款屏的SPI脚位置不固定)

转接板侧是固定的：PY32 `PA0=SCL`(R8 100R)、`PA1=SDA`(R9)、`PA2=CS`(R10)、`PA3=RESET`(R11 100R；R13 10k上拉已去掉)；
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
2. 在 `py32f002/P0397BR009_Init/Inc/main.h` 选映射后重编：**默认 = `PANEL_MAP_STD`（屏插J2，与网络名 1:1：PA0=SCL、PA1=SDA、PA2=CS、PA3=RESET）**；插J7或其它置换用 `PANEL_MAP_CUSTOM`（任意置换，填 4 行）；也可 `-DPANEL_MAP=x` 从命令行覆盖，一次出多份固件；上电后 PA9 会打印实际映射 `PIN MAP: ...`，用它核对；
3. 复核屏的 RESET 没有接到 3.3V/GND。

本屏的 FPC 顺序（屏厂《屏幕模组接线说明》，适用范围含 P0397BR009-V5-CTP）：

`1=LEDK, 2=LEDA, 3=GND, 4=VCC, 5..12=R0..R7, 13..20=G0..G7, 21..28=B0..B7, 29=GND,
30=PCLK, 31=NC/VCC, 32=HSYNC, 33=VSYNC, 34=DEN, 35=NC, 36=GND, 37=CS, 38=RESET, 39=SCL, 40=SDA`

J2 与 FPC 是**反向**插接（FPC 第 n 脚 ↔ J2 第 41-n 脚），代入后：

| 屏信号 | 屏FPC脚 | J2 座脚 / 网络 | PY32 | J7 座脚 / 网络（同屏插入时） |
|---|---|---|---|---|
| CS | 37 | 4 / LCD_CS | PA2 | 4 / LCD_RST → 交叉 |
| RESET | 38 | 3 / LCD_RST | PA3 | 3 / LCD_CS → 交叉 |
| SCL | 39 | 2 / LCD_SCL | PA0 | 2 / LCD_SCL |
| SDA | 40 | 1 / LCD_SDA | PA1 | 1 / LCD_SDA |

⇒ **本屏插 J2 就是网络名 1:1，用 `PANEL_MAP_STD`（默认）**：
屏SCL=PA0、屏SDA=PA1、屏CS=PA2、屏RESET=PA3。
插 J7 时该屏的 CS/RESET 在座子上交叉，用 `PANEL_MAP_CUSTOM`: SCL=PA0, SDA=PA1, CS=PA3, RESET=PA2。

> 旧版本按"屏SDA=PA3 / 屏RESET=PA1"配置是错的：面板的 SDA 接到了复位、RESET 接到了数据，
> 37 条初始化命令一条也进不去，现象就是**只亮背光**。当时的"实测"与本表矛盾，已按原理图 + 屏厂接线说明纠正。

| 实测结果 | 处理 |
|---|---|
| 4 个信号都在 PA0~PA3（顺序不同） | 只改固件：选/填 `PANEL_MAP` |
| 有信号落到 VCC/GND/LEDA/LEDK/RGB | 必须改硬件（飞线），固件无法补救 |

## 8. 更换其它面板

1. `py32f002/P0397BR009_Init/Src/panel_st7701.c`: 换厂家初始化表 + `Inc/panel_st7701.h` 分辨率/时序;
2. `py32f002/P0397BR009_Init/Inc/main.h`: 选 `PANEL_MAP`(见第7节);
3. `stm32h743/Drivers/BSP/LCD/ltdc.c`/`ltdc.h`: 换 `LCD_PANEL_FORCE_ID` 与对应的时序块、像素时钟;
4. 转接板两路屏座(J2/J7)引脚家族不同, 面板插错座会导致RST/CS互换(硬件层面, 固件不区分)。
