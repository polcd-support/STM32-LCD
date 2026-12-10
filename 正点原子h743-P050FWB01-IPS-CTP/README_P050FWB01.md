# P050FWB01-IPS-CTP 双MCU屏幕转接板 — 开发说明

转接板: `H743_RGB_Adapter.pdf` (REV 0.1-DRAFT) —— 40pin宿主线 → RGB565 → 两路40pin屏座(二选一)。
面板: **P050FWB01-IPS-CTP** (480×854, ST7701S, RGB565, 电容触摸 **GT911/FT6236(自动识别)**)。
参考实现: `ESP32-LCD/IDF/P050FWB01-IPS-CTP` (esp_lcd_st7701 + esp_lcd_panel_io_3wire_spi + GT911)。

## 1. 分工

| 角色 | 器件 | 职责 | 工程 |
|---|---|---|---|
| 宿主 | STM32H743(阿波罗) | LTDC 480×854@28MHz RGB565、GT911/FT6236触摸、背光、等待READY；精简演示例程(LOGO/文字/纯色/彩条/灰阶/触摸画板) | `stm32h743/` (Keil MDK, AC5) |
| 初始化 | PY32F002AW15S6TU | 3线SPI(9bit)发送ST7701S初始化表(45条)、面板复位、READY握手、TX日志 | `py32f002/P050FWB01_Init/` (MDK + EIDE/GCC) |

PY32 只做屏幕SPI初始化, H743 只做RGB时序 + 触摸 + 背光 —— 与原理图 "04 - PY32 display initialization" 一致。

```mermaid
sequenceDiagram
    participant H as STM32H743
    participant P as PY32F002A
    participant L as 面板(ST7701S+GT911/FT6236)
    Note over H,P: 上电 (R16 0R: 宿主复位同时复位PY32)
    P->>L: READY=0, CS=1, SCL/SDA空闲低
    P->>L: 等电源稳定50ms → RST低10ms → 高, 等120ms
    P->>L: 3线SPI: MADCTL(0x36=00) / COLMOD(0x3A=50) / 45条初始化表(屏厂ESP32例程)
    P->>H: READY=1 (PA6→PG3)
    H->>L: LTDC 480×854@28MHz + 层/帧缓存配置(SDRAM)
    H->>P: 读PG3(≤1000ms)确认READY
    H->>L: 背光(PB5)打开 → 运行 lcd_demo 状态机
    H->>L: 软I2C(PH6/PI3)自动识别GT911/FT6236, 扫描触摸
```

## 2. 面板与接口参数

| 项目 | 值 |
|---|---|
| 分辨率 | 480(行内像素) × 854(行数) |
| 像素时钟 | 28MHz (LTDC PLL3: M=25, N=280, R=10) |
| 水平时序 | HSW=10, HBP=30, HFP=80 (htotal=600) |
| 垂直时序 | VSW=4, VBP=15, VFP=12 (vtotal=885)，按面板时序图 |
| 刷新率 | ≈52.7Hz (28MHz / (600×885))；若要用图中59.58Hz，需把PCLK提到约31.6MHz |
| 数据格式 | RGB565 (H743 R3~R7/G2~G7/B3~B7 → 面板 R0~R4/G0~G5/B0~B4, 标准RGB565接线) |
| 3线SPI | SCL空闲低、上升沿采样、DC=0命令/DC=1数据、MSB first、≈500kHz |
| MADCTL / COLMOD | 0x00 (RGB顺序不镜像) / **0x50 (16bit, VIPF=0101)** — 标准RGB565接线；若仍是旧版"高位对高位、低位接地"接法，须改回 0x70(24bit) |
| 初始化表 | **45条**，逐条照搬屏厂ESP32例程 `ESP32-LCD/IDF/P050FWB01-IPS-CTP/main/Src/lcd.c` 的 `lcd_init_cmds[]`，含表尾 `0x11`+120ms、`0x29`+20ms |
| 背光 | PB5 → U4(SY7200ABC) EN/PWM, 12kHz PWM, 0~100 对应 TIM3->CCR2 |
| 触摸 | **GT911(0x5D/0x14) / FT6236(0x38) 自动识别**, 宿主侧软I2C: PH6=SCL, PI3=SDA, PH7=INT, PI8=RST |

引脚对应(宿主 J1 ↔ 面板 ↔ PY32):

| 信号 | H743 | PY32 | 说明 |
|---|---|---|---|
| RGB565 | PH9~PH12,PG6 (R3~R7), PH13~PH15,PI0~PI2 (G2~G7), PG11,PI4~PI7 (B3~B7) | — | LTDC AF14, 经33R排阻 |
| PCLK/HSYNC/VSYNC/DE | PG7 / PI10 / PI9 / PF10 | — | LTDC AF14 |
| LCD_SCK / SDA / CS (转接板网络) | — | PA0 / PA1 / PA2 | 3线SPI(各经100R) |
| LCD_RST (转接板网络) | — | PA3 | 经100R (R13 10k上拉已去掉) |
| READY | PG3 (输入, 下拉) | PA6 (输出) | PY32初始化完成=高 |
| 背光 | PB5 (TIM3_CH2 PWM) | — | U4 EN/PWM |
| 触摸SCL/SDA | PH6 / PI3 (软件I2C) | — | GT911/FT6236 |
| 触摸INT/RST | PH7 / PI8 | — | GT911/FT6236 |

本屏FPC 40pin顺序与P0397BR009/P045IVR04相同(屏厂《屏幕模组接线说明》):
`1=LEDK, 2=LEDA, 3=GND, 4=VCC, 5..12=R0..R7, 13..20=G0..G7, 21..28=B0..B7, 29=GND,
30=PCLK, 31=NC/VCC, 32=HSYNC, 33=VSYNC, 34=DEN, 35=NC, 36=GND, 37=CS, 38=RESET, 39=SCL, 40=SDA`
J2 与 FPC 反向插接(FPC第n脚 ↔ J2第41-n脚)，因此插J2就是网络名1:1:
屏SCL→PA0、屏SDA→PA1、屏CS→PA2、屏RESET→PA3 ⇒ **PANEL_MAP_STD(默认)**。

## 3. STM32H743 工程

| 目录/文件 | 说明 |
|---|---|
| `User/main.c` | `sys_stm32_clock_init(400MHz)` → `delay_init` → `usart_init(115200)` → `sdram_init()` → `lcd_demo()` |
| `User/lcd_demo.c/h` | 演示状态机：LOGO → 文字 → 纯色 → 彩条 → 灰阶(横4块) → 触摸画板(右下角Clear按钮)；所有坐标用 `lcddev.width/height`，随分辨率自动适配 |
| `User/pic.c/h` | LOGO 图片(260×238 RGB888) |
| `Drivers/BSP/LCD/ltdc.c/h` | ① 强制面板ID `LCD_P050FWB01_ID`(0x5085); ② 480×854 时序 + `ltdc_clk_set(280,25,10)`=28MHz; ③ `ltdc_init()` 末尾等待PY32 READY(PG3)并门控背光; ④ `LCD_PANEL_DEFAULT_DIR`=1(竖屏) |
| `Drivers/BSP/LCD/lcd.c/h` | RGB屏背光门控、方向、汉字显示、颜色诊断(默认关闭) |
| `Drivers/BSP/TOUCH/gt911.c/h` | **GT911独立驱动**：16位寄存器、软件I2C、复位选地址0x5D(无应答自动试0x14)、读产品ID、**五点扫描**(`gt_touch.points[5]`)、按 `lcddev.dir` 换算坐标，`gt911_read_pos()` 取任意触点 |
| `Drivers/BSP/TOUCH/ft5206.c/h` | **FT5206/FT5426/FT6236/FT6x36独立驱动**：单字节寄存器、软件I2C、查询模式、多点/坐标换算 |
| `Drivers/BSP/TOUCH/touch.c/h` | **触摸自动识别**：先探测GT911(0x5D→0x14)，失败再探测FT6x36(0x38)；统一 `touch_init()/touch_scan()` 接口 |
| `Drivers/BSP/TOUCH/ctiic.c/h` | 软件模拟I2C(PH6=SCL, PI3=SDA) |
| `Drivers/BSP/SDRAM/*` | 外部SDRAM(帧缓存 0xC0000000) |
| `Drivers/SYSTEM/*` | sys(时钟/GPIO)、delay、usart(printf) |
| `Projects/MDK-ARM/atk_h743.uvprojx` | Keil工程文件表(13个C + 启动文件 + readme)，宏 `STM32H743xx`，输出 `Output/atk_h743.hex` |

工作方式要点:
- 开机方向由 `ltdc.h` 的 `LCD_PANEL_DEFAULT_DIR` 决定: **`1` = 竖屏(480×854, 默认)**, `0` = 横屏(854×480, 绘制旋转90°)；触摸换算自动跟随。
- 帧缓存 `ltdc_lcd_framebuf[1280][854]`(0xC0000000) 足够 480×854×2=819KB。
- GT911 I2C地址为0x5D(写0xBA/读0xBB)或0x14(写0x28/读0x29)。复位时INT=0，驱动先试0x5D，无应答再直接试0x14；复位后INT释放为输入上拉。
- 背光在 `lcd_init()`/`ltdc_init()` 阶段受 READY 门控。

## 4. PY32 固件 (`py32f002/P050FWB01_Init/`)

| 文件 | 说明 |
|---|---|
| `Src/main.c` | HSI 24MHz → 先拉低READY → GPIO/日志 → `panel_st7701_init()` → READY=1 |
| `Src/panel_st7701.c` | 3线SPI(9bit)软件时序 + 复位时序 + **45条**ST7701S初始化表 |
| `Inc/panel_st7701.h` | 分辨率/时序/复位延时/SPI半周期参数 |
| `Inc/main.h` | **`PANEL_MAP`(屏脚→PY32脚映射)**, 默认 `PANEL_MAP_STD`(屏插J2) |
| `Src/py32f0xx_hal_msp.c` | USART1_TX = PA9(AF1) |
| `MDK-ARM/` | Keil MDK 工程 `P050FWB01_Init.uvprojx` |
| `EIDE/` | EIDE/GCC 工程: Makefile + 链接脚本 + 启动文件 |

初始化表来源与差异(**逐条照搬屏厂ESP32例程** `lcd_init_cmds[]`)，与上一块屏 P0397BR009-V5-CTP(480×800) 对比：

| 项目 | P0397BR009-V5-CTP(480×800) | **本工程(P050FWB01-IPS-CTP)** |
|---|---|---|
| 表条数 | 34条(+3条板级前缀) | **45条**(+3条板级前缀) |
| 开头 | `0x11`(Sleep Out)+20ms | **Command2页0x13 `0xFF`+`0xEF=08`**, 表尾才发0x11 |
| BK0 `0xB0`/`0xB1`(伽马) | 该型号自己的2×16字节 | **该型号的2×16字节(值不同)** |
| BK1 `0xB0`~`0xD0` | `4D/3E/07/80/47/85/21/10/78/78/88` | `56/3A/87/80/4E/85/10/10/78/78/88`(+`0xBC=03`) |
| BK0/BK1 `0xE0`~`0xEF` | 参数组1 | **参数组完全不同(含0xE1/0xE2/0xE5/0xE8/0xED/0xEF)** |
| 表尾 | `0x11`+20ms、`0x29`+20ms | `0xE8(00 0E)` → `0x11`+120ms → `0x13`页 `0xE8(00 0C)`+10ms → `0xE8(00 00)` → `0xE6(16 7C)` → `0x29`+20ms |
| 延时合计 | 表内40ms | **表内150ms** |

本机附加的**板级**命令(屏厂表之前发送, 与面板型号无关, 换屏厂表也要保留):
`0xFF=77 01 00 00 00`(关闭Command2) → `0x36=0x00`(MADCTL) → `0x3A=0x50`(COLMOD 16bit/RGB565)。

编译 —— Keil MDK:
```
打开 py32f002/P050FWB01_Init/MDK-ARM/P050FWB01_Init.uvprojx
目标 PY32F002Ax5_Project → Build  (输出 MDK-ARM/Output/P050FWB01_Init.hex)
器件包: PY32F0xx_DFP(SDK已附带: PY32F0xx_Firmware_V1.5.0/Packs/MDK/Puya.PY32F0xx_DFP.1.2.6.pack)
```
编译 —— EIDE / GCC:
```
cd py32f002/P050FWB01_Init/EIDE
make GCC_PATH=<gcc-arm-none-eabi>/bin
# 输出 EIDE/Project/P050FWB01_Init.elf/.hex/.bin
```

## 5. 验证情况

已验证(本机无Keil/AC5, 使用 ARM GNU 10.2.1 做真实编译 + 静态检查):
- **PY32 固件全量编译通过**: `EIDE/Project/P050FWB01_Init.elf`, text=5600B/data=212B/bss=1124B, 0 error。
- **H743 全部源文件用 arm-none-eabi-gcc (Cortex-M7) 编译通过**, 0 error; 仅有的告警来自原有代码
  (`lcd.c` char下标、`usart.c` AC5专有pragma、`sys.h` static未用)。`ltdc.c` 的 AC5 专有
  `__attribute__((at()))` 在GCC校验时用等价 `section` 属性临时副本编译, 工程文件本身未改。
- **初始化表逐条比对**: 从编译出的 ELF 中按 `st7701_init_tbl` 反读出45条 `(cmd, data, delay)`,
  与 ESP32 参考例程 `lcd_init_cmds[]` 解析结果 **45/45 完全一致**; 表前3条板级命令也一致。
- **3线SPI 引脚级回放**: 用宿主编译真实的 `panel_st7701.c`(stub HAL 记录每次GPIO/延时), 把波形解码回命令:
  共 **48条命令**(3条板级前缀 + 45条初始化表), 命令/参数/顺序与参考完全一致;
  延时序列为 `50 / 10 / 120 / 120 / 10 / 20 ms`, 合计 **330ms** < `LCD_READY_TIMEOUT_MS`(1000ms)。
- **GT911 主机级协议测试通过**: 模拟GT911从机, 验证复位期间INT=0选中0x5D、产品ID读取为`911`、
  多点状态(2点)解析、坐标/触点ID/面积、竖屏直通与横屏旋转换算、状态寄存器0x814E清零、`gt911_read_pos()`;
  错误产品ID能正确返回失败；另模拟0x5D被NACK，验证自动切到0x14并读到`911`。
- **LTDC时序(按面板时序图)**: HSW10/HBP30/HFP80、VSW4/VBP15/VFP12、PCLK 28MHz;
  寄存器 `BPCR=0x00270012` / `AWCR=0x02070368` / `TWCR=0x02570374`,
  有效区为第19~872行共854行, vtotal=885, ≈52.7Hz。
- **触摸自动识别测试通过**: 模拟FT6236从机, `touch_init()`识别为FT6x36并正确读取坐标; GT911五点驱动保留。
- Keil 工程静态检查: XML合法; H743工程13个C源文件+启动文件+readme全部存在; PY32工程源文件/启动文件全部存在;
  H743宏 `STM32H743xx`, PY32宏 `USE_HAL_DRIVER/PY32F002Ax5`; 工程内同时包含 `gt911.c`、`ft5206.c`、`touch.c`(自动识别)。

未验证(无硬件):
- 实际显示方向/颜色/时序、GT911/FT6236上板触控(方向/灵敏度/多点)、背光门控与PY32握手时序;
- Keil AC5 真实编译(本机未安装Keil, 工程文件已按原环境保留AC5配置)。

## 6. 上板排错

| 现象 | 检查 |
|---|---|
| 只亮背光(有背光无图像) | ① PY32 PA9(115200) 是否打印 `PIN MAP: SCL=PA0 SDA=PA1 CS=PA2 RST=PA3 (STD, 屏插J2)` 和 `panel init done, READY=1`; ② 断电用万用表复核: 屏FPC40(SDA)→PA1、FPC38(RESET)→PA3、FPC37(CS)→PA2、FPC39(SCL)→PA0(插J2时); ③ H743 串口是否打印 `LCD READY(PG3):1`; ④ 逻辑分析仪: PG7(PCLK)=28MHz, PI9(VSYNC)≈52.7Hz, PF10(DE)有波形; ⑤ PCLK/DE正常但仍黑 → 抓 PY32 的3线SPI(PA0/PA1/PA2/PA3)应为48条命令 |
| 背光不亮 | 量 PG3(READY) 是否为高; PY32 的PA9日志是否输出 `panel init done, READY=1`; 串口会打印 `LCD READY(PG3):0/1` |
| 花屏/抖动/闪 | 像素时钟与时序(当前 28MHz / HSW10 HBP30 HFP80 / VSW4 VBP15 VFP12); 检查FFC与33R排阻; 面板手册允许时可提高PCLK(如 `ltdc_clk_set(320,25,10)`=32MHz → 约60Hz) |
| 纯色正常但灰度/图片偏色 | **先查 COLMOD**：标准RGB565接线 ⇒ `0x3A` 必须是 **0x50**(16bit)。写成 0x70(24bit) 时面板按高位取数，与转接板接法不匹配 ⇒ 灰度、图片颜色错乱。旧版"高位对高位、低位接地"接线则相反，需用 0x70 |
| 纯色正常但中性灰偏红/偏青 | 本版已用该型号初始化表(gamma/VCOM) —— 若仍有残留偏色，用 `ltdc.h` 的 `LTDC_WB_R_PCT`(红色增益%, 默认100)微调 |
| 图像上下/左右反 | PY32 初始化表首部 `0x36`(MADCTL): 上下反=`0x80`(MY), 左右反=`0x40`(MX), 都反=`0xC0` |
| 触摸无反应 | ① 串口看 `CTP: GT911` / `CTP: FT6x36` / `CTP: none`; ② **触摸FPC必须反插到J5**(本屏触摸座序 RST,INT,SDA,SCL,GND,VCC；J5座序 VCC,GND,SCL,SDA,INT,RST；正插会把RST接VCC、INT接GND、SDA/SCL互换); ③ 量 PI8(RST)、PH7(INT)、PH6(SCL)、PI3(SDA) 到屏CTP座; ④ 以上都对仍为none，查模组触摸IC型号 |
| 触摸X/Y反或轴交换 | 改当前识别到的驱动(`gt911.c` 或 `ft5206.c`)的 scan(): 竖屏(dir=1)分支里交换x/y或对 `x`/`y` 取 `(pheight-1-...)` |
| 颜色红蓝反 | PY32 初始化表首部 `0x36` 由 `0x00` 改 `0x08`(BGR) |
| PY32未烧写/损坏 | H743 等READY 1s后不开背光, 串口打印 `LCD READY(PG3):0` |

## 7. SPI/复位引脚确认(这几款屏的SPI脚位置不固定)

转接板侧固定：PY32 `PA0=SCL`、`PA1=SDA`、`PA2=CS`、`PA3=RESET`；屏座只把这4个网络引到第1~4脚。
本屏FPC的37~40脚正好是 CS/RESET/SCL/SDA，插J2即1:1(PANEL_MAP_STD)；插J7时CS/RESET交叉，
用 `PANEL_MAP_CUSTOM`: SCL=PA0, SDA=PA1, CS=PA3, RESET=PA2。

每块屏的确认流程(断电、不插屏、万用表通断档):
1. 量屏的 SCL/SDA/CS/RESET 分别通到 PY32 的 PA0~PA3 的哪一个;
2. 在 `Inc/main.h` 选/填映射后重编，上电后PA9会打印 `PIN MAP: ...` 核对;
3. 复核屏的 RESET 没有接到 3.3V/GND。

| 实测结果 | 处理 |
|---|---|
| 4 个信号都在 PA0~PA3(顺序不同) | 只改固件：选/填 `PANEL_MAP` |
| 有信号落到 VCC/GND/LEDA/LEDK/RGB | 必须改硬件(飞线)，固件无法补救 |

## 8. 更换其它面板

1. `py32f002/P050FWB01_Init/Src/panel_st7701.c`: 换厂家初始化表 + `Inc/panel_st7701.h` 分辨率/时序;
2. `py32f002/P050FWB01_Init/Inc/main.h`: 选 `PANEL_MAP`(见第7节);
3. `stm32h743/Drivers/BSP/LCD/ltdc.c`/`ltdc.h`: 换 `LCD_PANEL_FORCE_ID` 与对应的时序块、像素时钟;
   **时序以面板厂家时序图/工具为准**(本面板: HSW10/HBP30/HFP80, VSW4/VBP15/VFP12, 28MHz);
   若没有厂家时序，可用初始化表 `0xC1` 的 VBP/VFP 做交叉核对;
4. 触摸IC已做GT911/FT6x36自动识别；若换成其它IC，改 `Drivers/BSP/TOUCH/touch.c/h` 的探测顺序即可;
5. 转接板两路屏座(J2/J7)引脚家族不同, 面板插错座会导致RST/CS互换(硬件层面, 固件不区分)。
