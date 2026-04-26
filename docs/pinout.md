# 引脚分配表

## 硬件清单

| 外设 | 型号 | 数量 | 接口 |
|------|------|------|------|
| LCD | ST7789 1.54" 240x240 | 1 | SPI |
| LED 环 | WS2812 x12 | 1 | 单线 |
| 旋转编码器 | EC11 | 1 | GPIO + 中断 |
| 按键 | 轻触开关 | 1 | GPIO |
| 舵机 | SG90 | 1 | PWM (LEDC) |
| 蜂鸣器 | 无源 | 1 | PWM |

## 引脚定义 (config.h)

| 功能 | 引脚号 | 说明 |
|------|--------|------|
| **LCD** | | |
| LCD_MOSI | GPIO 11 | SPI 数据线 |
| LCD_SCLK | GPIO 12 | SPI 时钟线 |
| LCD_CS | GPIO 10 | SPI 片选 |
| LCD_DC | GPIO 13 | 数据/命令选择 |
| LCD_RST | -1 | 软件复位（硬件未引出） |
| LCD_BL | GPIO 15 | 背光控制 |
| **LED 环** | | |
| LED_PIN | GPIO 7 | WS2812 数据输入 |
| **旋转编码器** | | |
| EC11_CLK | GPIO 38 | 编码器 A 相 |
| EC11_DT | GPIO 39 | 编码器 B 相 |
| EC11_SW | GPIO 40 | 编码器按键 |
| **按键** | | |
| BTN_PIN | GPIO 4 | 独立开始/暂停键 |
| **舵机** | | |
| SERVO_PIN | GPIO 2 | SG90 PWM 信号 |
| **蜂鸣器** | | |
| BUZZER_PIN | GPIO 18 | 无源蜂鸣器 PWM |

## SPI 配置

```cpp
#define LCD_SPI_FREQUENCY 8000000   // 8MHz
#define LCD_SPI_MODE SPI_MODE0
#define LCD_COLSTART 0
#define LCD_ROWSTART 80             // 1.54" 屏偏移
```

## LED 安全参数

```cpp
#define LED_BRIGHTNESS_IDLE    12   // 待机亮度 (0-255)
#define LED_BRIGHTNESS_EFFECT  24   // 特效亮度
```

## 注意事项

1. **GPIO 2**: 部分 ESP32 开发板该引脚连接板载 LED，使用舵机时需注意冲突
2. **GPIO 15**: 上电时可能有 PWM 信号输出，背光可能闪一下
3. **WS2812**: 建议使用 5V 供电 + 3.3V 信号（ESP32 GPIO 驱动能力足够）
4. **EC11**: 未使用硬件中断，软件轮询 5ms 已足够捕获所有状态变化
