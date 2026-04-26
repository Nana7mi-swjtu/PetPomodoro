#ifndef CONFIG_H
#define CONFIG_H

// ==================== 引脚定义 ====================

// SPI LCD (ST7789 1.54" 240x240)
#define LCD_MOSI  11
#define LCD_SCLK  12
#define LCD_CS    10
#define LCD_DC    13
// 该模块资料未引出独立 RST，引脚保留为 -1 走软件复位。
#define LCD_RST   -1
#define LCD_BL    15
#define LCD_SPI_FREQUENCY 8000000
#define LCD_SPI_MODE SPI_MODE0
#define LCD_COLSTART 0
#define LCD_ROWSTART 80

// WS2812 LED 环
#define LED_PIN   7
#define LED_COUNT 12

// EC11 旋转编码器
#define EC11_CLK  38
#define EC11_DT   39
#define EC11_SW   40

// 普通按键（开始/暂停）
#define BTN_PIN   4

// SG90 舵机
#define SERVO_PIN 2

// 无源蜂鸣器
#define BUZZER_PIN 18

// ==================== 外设开关 ====================

#define ENABLE_LED_RING  true
#define ENABLE_BUZZER    true
#define ENABLE_SERVO     true

// ==================== LED 安全参数 ====================

#define LED_BRIGHTNESS_IDLE    12
#define LED_BRIGHTNESS_EFFECT  24

// ==================== 番茄钟参数 ====================

#define FOCUS_DURATION_SEC     (25 * 60)   // 专注时长 25min
#define SHORT_BREAK_SEC        (5 * 60)    // 短休息 5min
#define LONG_BREAK_SEC         (15 * 60)   // 长休息 15min
#define FOCUS_SESSIONS_FOR_LONG 3           // 几次短休息后进入长休息
#define MIN_DURATION_SEC       60
#define MAX_DURATION_SEC       3600

// ==================== UI 参数 ====================

#define SCREEN_W  240
#define SCREEN_H  240
#define DISPLAY_REFRESH_MS 100

// ==================== FreeRTOS 任务配置 ====================

#define TASK_DISPLAY_STACK   6144
#define TASK_INPUT_STACK     2048
#define TASK_FEEDBACK_STACK  2048
#define TASK_POMODORO_STACK  2048

#define TASK_DISPLAY_PRIORITY  2
#define TASK_INPUT_PRIORITY    3
#define TASK_FEEDBACK_PRIORITY 1
#define TASK_POMODORO_PRIORITY 2

#endif // CONFIG_H
