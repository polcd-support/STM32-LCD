# P023B029-IPS 双MCU屏幕转接板 — 开发说明

转接板: `H743_RGB_Adapter.pdf` (REV 0.1-DRAFT) —— 40pin宿主线 → RGB565 → 两路40pin屏座(二选一)。
面板: **P023B029-IPS (480×360, ST7701S, RGB565, 电容触摸 FT6336U)**。
本工程由 `正点原子h743-P045VR04-IPS` 复制而来，初始化表与RGB时序全部换成
`ESP32-LCD/IDF/P023B029-IPS` 参考工程的值。

## 1. 分工

| 角色 | 器件 | 职责 | 工程 |
|---|---|---|---|
| 宿主 | STM32H743(阿波罗) | LTDC 480×360@16MHz RGB565、FT6336U触摸、背光、等待READY；精简演示例程(LOGO/文字/纯色/彩条/灰阶/触摸画板) | `stm32h743/` (Keil MDK, AC5) |
| 初始化 | PY32F002AW15S6TU | 3线SPI(9bit)发送ST7701S初始化表、面板复位、READY握手、TX日志 | `py32f002/P023B029_Init/` (Keil/EIDE) |

```mermaid
sequenceDiagram
    participant H as STM32H743
    participant P as PY32F002A
    participant L as 面板(ST7701S+FT6336U)
    Note over H,P: 上电(R16 0R: 宿主复位同时复位PY32)
    P->>L: READY=0, CS=1, SCL/SDA空闲低
    P->>L: 等电源稳定 → RST低10ms → 高, 等120ms
    P->>L: 3线SPI: 0xFF(关闭Command2) / 0x36=00 / 0x3A=50 / 43条初始化表
    P->>H: READY=1 (PA6→PG3)
    H->>L: LTDC 480×360@16MHz + 帧缓存配置(SDRAM)
    H->>P: 读PG3(≤1000ms)确认READY
    H->>L: 背光(PB5)打开 → 运行 lcd_demo 状态机
    H->>L: 软I2C(PH6/PI3)初始化FT6336U, 扫描触摸
```

## 2. 面板与接口参数（与参考工程一致）

| 项目 | 值 |
|---|---|
| 分辨率 | 480(行内像素) × 360(行数) |
| 像素时钟 | 16MHz (LTDC PLL3: M=25, N=320, R=20) |
| 水平时序 | HSW=4, HBP=26, HFP=24 (htotal=534) |
| 垂直时序 | VSW=2, VBP=28, VFP=12 (vtotal=402) |
| 刷新率 | ≈74.5Hz (16MHz / (534×402)) |
| 数据格式 | RGB565 (H743 用 R3~R7 / G2~G7 / B3~B7；面板 16bit 模式取 R0~R4/G0~G5/B0~B4，转接板需按此映射) |
| 3线SPI | SCL空闲低、上升沿采样、DC=0命令/DC=1数据、MSB first、≈500kHz |
| MADCTL / COLMOD | `0x00` (RGB顺序不镜像) / `0x50` (16bit, VIPF=0101) |
| 背光 | PB5 → U4(SY7200ABC) EN/PWM |
| 触摸 | FT6336U, 软I2C PH6=SCL/PI3=SDA, INT=PH7, RST=PI8 |

## 3. ⚠ P023B029 不能直插 J2/J7（硬件必须飞线）

| 面板 40pin (P023B029) | 转接板 J2/J7 |
|---|---|
| 1 LEDK / 2 LEDA / 3 GND / 4 VCC | 1 SDA / 2 SCL / 3 RESET / 4 CS |
| 5~28 RGB, 30 PCLK, 32 HSYNC, 33 VSYNC, 34 DE | 5~36 RGB/VCC |
| **37 CS / 38 RESET / 39 SCL / 40 SDA** | **37 VCC / 38 GND / 39 LEDA / 40 LEDK** |

直插会把屏的 SPI/复位脚接到电源和背光网络，必须飞线：
把屏的 **CS/RESET/SCL/SDA** 接到转接板 `R8~R11` 的 PY32 侧（网络 SCL/SDA/CS/RST）。
飞线后固件用默认的 `PANEL_MAP_STD`（`Inc/main.h`）：PA0=SCL、PA1=SDA、PA2=CS、PA3=RESET。
面板 SPI 脚位置为按参考例程引脚推断，上板前必须断电用万用表通断实测。

## 4. STM32H743 工程

原综合测试例程已精简（删 `Middlewares/*`、`User/APP/*`、无关 BSP、uC-OS2）。

| 目录/文件 | 说明 |
|---|---|
| `User/main.c` | `sys_stm32_clock_init(400MHz)` → `delay_init` → `usart_init(115200)` → `sdram_init()` → `lcd_demo()` |
| `User/lcd_demo.c/h` | 演示状态机：LOGO(260×238) → 文字 → 纯色 → 彩条 → 灰阶4块 → 触摸画板(右下角Clear)；常量 `LOGO_DURATION 3000 / TEXT_DURATION 2000 / COLOR_FULL_INTERVAL 1000 / EFFECT_DURATION 3000 / BTN 60×30` |
| `User/pic.c/h` | LOGO 图片 260×238 RGB888(前8字节头)，写入帧缓存 |
| `Drivers/BSP/LCD/ltdc.c/h` | ① `ltdc_panelid_read()` 强制返回 `LCD_P023B029_ID (0x4586)`；② **480×360 时序 + `ltdc_clk_set(320,25,20)`=16MHz**；③ 末尾等PY32 READY(PG3)并用它门控背光；④ `LCD_PANEL_DEFAULT_DIR`=1(原生480×360，不旋转) |
| `Drivers/BSP/LCD/lcd.c/h` | RGB屏背光 `LCD_BL(lcd_ready_ok())`；`lcd_show_chinese()`；`LCD_COLOR_DIAG` 默认关闭 |
| `Drivers/BSP/TOUCH/ft5206.c/h` | 独立触摸驱动，兼容 FT5206/FT5426/FT6236/**FT6336U**/FT6x36；坐标按 `lcddev.dir` 换算 |
| `Drivers/BSP/TOUCH/ctiic.c/h` | 软件I2C(PH6=SCL, PI3=SDA) |
| `Drivers/BSP/SDRAM/*` | 外部SDRAM(帧缓存 0xC0000000) |
| `Drivers/SYSTEM/*` | `sys`/`delay`/`usart`；`SYS_SUPPORT_OS=0` |
| `Projects/MDK-ARM/atk_h743.uvprojx` | 11个C源文件 + 启动文件；宏 `STM32H743xx`；输出 `Output/atk_h743.hex` |

工作方式：
- `ltdc.h` 的 `LCD_PANEL_DEFAULT_DIR`：**`1` = 480×360 原生横屏(不旋转，默认)**；`0` = 360×480 旋转90°。
- 帧缓存 `ltdc_lcd_framebuf[1280][800]`(0xC0000000)，480×360×2=337KB，余量充足。
- 背光在 `lcd_init()`/`ltdc_init()` 阶段受 READY 门控。

## 5. PY32 固件 (`py32f002/P023B029_Init/`)

| 文件 | 说明 |
|---|---|
| `Src/main.c` | HSI 24MHz → 先拉低READY → GPIO/日志 → `panel_st7701_init()` → READY=1 |
| `Src/panel_st7701.c` | 3线SPI(9bit)软件时序 + 复位时序 + **43条 P023B029 初始化表** |
| `Inc/panel_st7701.h` | 480×360、时序 4/26/24、2/28/12、复位延时、SPI半周期 |
| `Inc/main.h` | `PANEL_MAP_STD`(默认)/`PANEL_MAP_P045VR04`/`PANEL_MAP_CUSTOM` |
| `Src/py32f0xx_hal_msp.c` | USART1_TX = PA9(AF1) |
| `MDK-ARM/` | `P023B029_Init.uvprojx` + MDK 启动文件 |
| `EIDE/` | EIDE/GCC: Makefile + `py32f002ax5.ld` + 启动文件 |

初始化表来源：`ESP32-LCD/IDF/P023B029-IPS/main/Src/lcd.c` 的 `lcd_init_cmds[]`（43条，逐条一致）。
表前固定发：`0xFF=77 01 00 00 00`（关闭Command2）→ `0x36=0x00`（MADCTL）→ `0x3A=0x50`（COLMOD 16bit）。

与 P045VR04 工程表的关键差异：BK1 `0xB8=0x20`（原0x21）、无 `0xB9`/`0xEC` 两条、
BK0 伽马 `0xB0/0xB1` 全部换成新屏值、`0xD0=0x88` 后 100ms、结尾 `0x11`+120ms → 0x13页
`0xE8=00 0E` → `0xE8=00 0C`+10ms → `0xE8=00 00` → `0x29`+20ms。

## 6. 验证情况

- **Keil MDK 真实编译通过（AC5 V5.06u7）**：
  - `py32f002/P023B029_Init/MDK-ARM/P023B029_Init.uvprojx` → 0 Error / 0 Warning，
    Code=4552B, RO=1156B, RW=208B, ZI=1096B（20KB Flash / 3KB RAM 内）。
  - `stm32h743/Projects/MDK-ARM/atk_h743.uvprojx` → 0 Error / 0 Warning，
    Code=25084B, RO=199816B, RW=40B, ZI=2052440B，已生成 `Output/atk_h743.hex`。
- **初始化表逐条比对通过**：从新 `panel_st7701.c` 反解析出的 43 条命令（命令/参数/延时）
  与 ESP32 参考 `lcd_init_cmds[]` **完全相同**。
- 时序参数与参考 `main/Inc/lcd.h` 一致：16MHz、4/26/24、2/28/12、480×360。
- 工程文件静态检查：PY32 工程文件表/包含路径/宏/输出名已改为 `P023B029_Init`；H743 工程文件表完整。

需上板确认（无硬件无法验证）：实际显示方向/颜色、FT6336U 触摸坐标方向、背光门控与PY32握手。

## 7. 上板排错

| 现象 | 检查 |
|---|---|
| 背光不亮/黑屏 | 量 PG3(READY)；PY32 的 PA9 日志(115200)应输出 `[PY32] P023B029-IPS init start` 与 `panel init done, READY=1`；串口打印 `LCD READY(PG3):0/1` |
| 花屏/抖动/闪 | 像素时钟与时序(16MHz / HSW4 HBP26 HFP24 / VSW2 VBP28 VFP12)；降频可试 `ltdc_clk_set(300,25,20)`=15MHz；检查FFC与33R排阻 |
| 纯色正常但灰度/图片偏色 | 先查 COLMOD：`0x50`(16bit)要求转接板按标准RGB565接线（H743 R3~R7→面板R0~R4 等）；若用"高位对高位、低位接地"接法，改回 `0x70`(24bit) |
| 图像上下/左右反 | PY32 表前 `0x36`(MADCTL)：上下反=`0x80`，左右反=`0x40`，都反=`0xC0` |
| 颜色红蓝反 | `0x36` 由 `0x00` 改 `0x08`(BGR) |
| 触摸X/Y反或轴交换 | 改 `ft5206.c` 中 `lcddev.dir` 分支：交换 `buf[0..1]`/`buf[2..3]` 或取 `(pheight-1-...)` |
| PY32未烧写/损坏 | H743 等READY 1s后不开背光，串口打印 `LCD READY(PG3):0` |

## 8. 更换其它面板

1. `py32f002/P023B029_Init/Src/panel_st7701.c`：换厂家初始化表；
2. `py32f002/P023B029_Init/Inc/panel_st7701.h`：分辨率/时序；
3. `py32f002/P023B029_Init/Inc/main.h`：`PANEL_MAP`；
4. `stm32h743/Drivers/BSP/LCD/ltdc.c`/`ltdc.h`：面板ID、时序块、像素时钟、默认方向。
