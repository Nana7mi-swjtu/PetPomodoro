# PetPomodoro 技术说明文档

> ESP32 宠物番茄钟：当前代码版本以 EC11 输入、番茄钟状态机、WS2812 进度环、蜂鸣器反馈和串口诊断为主；LCD 显示与像素宠物源码保留，但在入口文件中暂时未启用。

---

## 1. 项目架构总览

```
PetPomodoro.ino (入口)
├── config.h          - 引脚定义、外设开关、时长参数、任务参数
├── Pomodoro.h/.cpp   - 番茄钟核心逻辑（状态机 + 倒计时）
├── Input.h/.cpp      - EC11 旋钮 + 独立按键输入扫描
├── Feedback.h/.cpp   - WS2812、蜂鸣器、舵机反馈
├── Storage.h/.cpp    - Preferences 持久化存档
├── Display.h/.cpp    - TFT_eSPI LCD UI（当前入口未启用）
└── Pet.h/.cpp        - 16x16 像素宠物动画（随 LCD UI 保留）
```

当前 `PetPomodoro.ino` 中 `Display` 相关 `#include`、全局对象和 `display.begin()` 调用都被注释。`vTaskDisplay` 仍存在，但职责已经改为周期性更新 WS2812 进度环，而不是渲染 TFT 屏幕。

---

## 2. 运行模型

项目基于 ESP32 Arduino + FreeRTOS。入口 `setup()` 初始化串口、队列、模块、存档，然后创建 4 个 FreeRTOS 任务。`loop()` 不再自删除，而是保持运行，每秒输出状态和任务栈水位，避免 Native USB/串口后台服务被一并结束。

### 2.1 任务与队列

| 任务名 | 核心 | 优先级 | 周期/等待 | 当前职责 |
|--------|------|--------|-----------|----------|
| `vTaskInput` | Core 0 | 3 | 20ms | 扫描 EC11 旋钮、旋钮按键、独立按键，向 `xInputQueue` 推送输入事件 |
| `vTaskPomodoro` | Core 0 | 2 | 20ms | 清空输入队列、驱动番茄钟状态机、按 1s 间隔补偿 tick、向 `xFeedbackQueue` 推送反馈事件 |
| `vTaskDisplay` | Core 1 | 2 | `DISPLAY_REFRESH_MS`，当前 100ms | 根据番茄钟进度调用 `feedback.updateLEDProgress()` |
| `vTaskFeedback` | Core 0 | 1 | 队列等待 50ms | 消费 `xFeedbackQueue`，调用 `feedback.pushEvent()` 播放音效/灯效/舵机动作 |

队列定义：

```c
xInputQueue = xQueueCreate(8, sizeof(InputEvent));
xFeedbackQueue = xQueueCreate(8, sizeof(FeedbackEvent));
```

事件流：

```
InputTask --[xInputQueue]--> PomodoroTask --[xFeedbackQueue]--> FeedbackTask
                                  |
                                  v
                             DisplayTask
                         (读取状态并更新 LED 进度)
```

### 2.2 串口诊断

`logDebug()` 同时输出到 `Serial` 和 `Serial0`。`loop()` 每秒打印：

- 任务句柄是否创建成功
- 当前模式、剩余时间、运行状态、完成数、周期内完成数
- `Input`、`Pomodoro`、`Display`、`Feedback` 的任务状态
- 每个任务的 `uxTaskGetStackHighWaterMark()`

---

## 3. config.h 当前配置

### 3.1 引脚映射

LCD 引脚目前在 `config.h` 中整段注释：

```c
// #define LCD_MOSI  11
// #define LCD_SCLK  12
// #define LCD_CS    10
// #define LCD_DC    13
// #define LCD_RST   14
// #define LCD_BL    15
```

当前启用/保留的外设引脚：

| ESP32 引脚 | 用途 |
|-----------|------|
| GPIO 7 | WS2812 数据 |
| GPIO 38 | EC11 CLK |
| GPIO 39 | EC11 DT |
| GPIO 40 | EC11 SW |
| GPIO 4 | 独立开始/暂停按键 |
| GPIO 2 | SG90 舵机 PWM |
| GPIO 18 | 无源蜂鸣器 |

### 3.2 外设开关

```c
#define ENABLE_LED_RING  true
#define ENABLE_BUZZER    true
#define ENABLE_SERVO     true
#define SERVO_SELF_TEST_ON_BOOT true
```

当前默认启用 LED 环、蜂鸣器和舵机。启动时舵机会初始化到 90 度，并在 `SERVO_SELF_TEST_ON_BOOT` 开启时执行一次 60 -> 120 -> 90 度自检摆动；完成专注时执行摇尾巴动作。

### 3.3 LED 安全参数

```c
#define LED_COUNT              12
#define LED_BRIGHTNESS_IDLE    12
#define LED_BRIGHTNESS_EFFECT  24
```

亮度被限制在较低范围，适合桌面调试和降低 WS2812 供电压力。

### 3.4 番茄钟时长

当前代码处于测试时长配置：

```c
#define FOCUS_DURATION_SEC      (1 * 30)
#define SHORT_BREAK_SEC         (1 * 30)
#define LONG_BREAK_SEC          (1 * 30)
#define FOCUS_SESSIONS_FOR_LONG 3
#define MIN_DURATION_SEC        5
#define MAX_DURATION_SEC        3600
```

也就是专注、短休息、长休息都为 30 秒。注释里的 25/5/15 分钟不是当前宏值，需要恢复正式番茄钟时长时再改回对应秒数。

### 3.5 FreeRTOS 任务配置

```c
#define TASK_DISPLAY_STACK   4096
#define TASK_INPUT_STACK     2048
#define TASK_FEEDBACK_STACK  2048
#define TASK_POMODORO_STACK  2048

#define TASK_DISPLAY_PRIORITY  2
#define TASK_INPUT_PRIORITY    3
#define TASK_FEEDBACK_PRIORITY 1
#define TASK_POMODORO_PRIORITY 2
```

---

## 4. Pomodoro 状态机

### 4.1 数据结构

```c
enum PomodoroMode {
    MODE_FOCUS,
    MODE_SHORT_BREAK,
    MODE_LONG_BREAK
};

struct PomodoroState {
    uint32_t remainingSec;
    uint32_t totalSec;
    bool isRunning;
    PomodoroMode mode;
    uint8_t completedCount;
    uint8_t sessionCount;
    bool wasAbandoned;
    bool justCompleted;
};
```

### 4.2 核心行为

| 方法 | 当前行为 |
|------|----------|
| `begin()` | 初始化为 `MODE_FOCUS`、未运行、剩余时长为 `FOCUS_DURATION_SEC` |
| `tick()` | 仅运行中生效；每次减少 1 秒，归零后调用 `onComplete()` |
| `startPause()` | 切换 `isRunning` |
| `reset()` | 停止计时，并把剩余/总时长重置为当前 `durationSec` |
| `adjustDuration(deltaSec)` | 仅未运行时生效；按 `MIN_DURATION_SEC` 到 `MAX_DURATION_SEC` 限制 |
| `skip()` | 仅运行中生效；专注阶段跳过会进入短休息并设置 `wasAbandoned=true`，休息阶段跳过会回到专注 |
| `loadCompleted(count)` | 从 NVS 加载累计完成数 |
| `notifySessionComplete()` | 直接递增完成数；当前入口代码未调用 |

### 4.3 状态流转

```text
MODE_FOCUS 完成:
  completedCount++
  sessionCount++
  sessionCount >= 3 ? MODE_LONG_BREAK : MODE_SHORT_BREAK
  justCompleted = true

MODE_SHORT_BREAK / MODE_LONG_BREAK 完成:
  MODE_FOCUS

运行中的 MODE_FOCUS 被旋钮跳过:
  MODE_SHORT_BREAK
  completedCount 不增加
  wasAbandoned = true

运行中的休息阶段被旋钮跳过:
  MODE_FOCUS
```

`switchMode()` 会清除 `wasAbandoned` 和 `justCompleted`，但 `skip()` 在专注阶段切到短休息后会重新设置 `wasAbandoned=true`；`onComplete()` 在专注完成切到休息后会重新设置 `justCompleted=true`。

### 4.4 秒表补偿

`vTaskPomodoro` 每 20ms 运行一次，但不是简单每轮递减。它用 `lastTickMs` 记录上次 tick 时间，并在任务被延迟时用 `while (now - lastTickMs >= 1000)` 补齐漏掉的秒数。刚开始或从暂停恢复时会重新对齐 `lastTickMs`，避免暂停后立刻连跳。

---

## 5. Input 输入系统

### 5.1 输入事件

```c
enum InputEvent {
    EVENT_NONE,
    EVENT_ROTATE_LEFT,
    EVENT_ROTATE_RIGHT,
    EVENT_KNOB_PRESS,
    EVENT_BTN_PRESS
};
```

### 5.2 扫描逻辑

所有输入引脚使用 `INPUT_PULLUP`。`Input::scan()` 的当前规则：

- EC11 `CLK` 发生变化且超过 50ms 消抖窗口时处理
- 只在 `CLK` 下降沿读取 `DT`
- `DT == LOW` 判定为 `EVENT_ROTATE_RIGHT`
- `DT == HIGH` 判定为 `EVENT_ROTATE_LEFT`
- EC11 按键按下低电平触发 `EVENT_KNOB_PRESS`
- 独立按键按下低电平触发 `EVENT_BTN_PRESS`

`pendingEvent` 每次只保留一个事件，`getEvent()` 读取后会清空为 `EVENT_NONE`。

### 5.3 输入到番茄钟操作的映射

| 输入事件 | 未运行时 | 运行中 |
|----------|----------|--------|
| `EVENT_BTN_PRESS` | 开始/暂停 | 开始/暂停 |
| `EVENT_ROTATE_LEFT` | 时长 -60 秒 | 跳过当前阶段 |
| `EVENT_ROTATE_RIGHT` | 时长 +60 秒 | 跳过当前阶段 |
| `EVENT_KNOB_PRESS` | 重置当前阶段计时 | 无操作 |

当前 `vTaskPomodoro` 没有为旋钮旋转发送 `FB_ROTATE_CLICK`，所以 `FB_ROTATE_CLICK` 事件类型已定义但入口逻辑暂未使用。

---

## 6. Feedback 反馈系统

### 6.1 反馈事件

```c
enum FeedbackEvent {
    FB_NONE,
    FB_START,
    FB_END,
    FB_COMPLETE,
    FB_TIMEOUT,
    FB_ROTATE_CLICK,
};
```

`vTaskPomodoro` 当前会发送：

- `FB_START`：阶段从未运行变为运行，且剩余时间等于总时间
- `FB_END`：检测到模式变化，且不是专注完成
- `FB_COMPLETE`：累计完成数增加时，同时写入 NVS

`FB_COMPLETE` 会播放完成旋律并触发快乐灯效。`FB_TIMEOUT` 和 `FB_ROTATE_CLICK` 已实现播放逻辑，但当前入口代码没有触发它们。

### 6.2 蜂鸣器

蜂鸣器使用 ESP32 Arduino 3.x LEDC API，当前实现与独立测试程序 `D:\Documents\Arduino\0417\buzzer\buzzer.ino` 保持一致：初始化时只绑定一次引脚，播放时用 `ledcChangeFrequency()` 改频率。

```c
ledcAttach(BUZZER_PIN, 440, 10);
ledcChangeFrequency(BUZZER_PIN, freq, 10);
ledcWrite(BUZZER_PIN, 511);
```

当前音效：

| 事件 | 音效 |
|------|------|
| `FB_START` | C5-E5-G5 上行三音，约 0.3 秒 |
| `FB_END` | G5-E5-C5 下行三音，约 0.3 秒 |
| `FB_COMPLETE` | C5-E5-G5-C6-G5-C6 完成旋律，约 0.9 秒 |
| `FB_TIMEOUT` | A4-A4-E4 警示三音，约 0.8 秒 |
| `FB_ROTATE_CLICK` | 1200Hz，25ms |

`buzzerNoTone()` 只写入 0 占空比静音，不再 `ledcDetach(BUZZER_PIN)`，避免每次音效重复 attach/detach。

### 6.3 WS2812 LED 环

LED 环使用 `Adafruit_NeoPixel(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800)`。`Feedback::begin()` 中会创建 `stripMutex`，因为 `vTaskDisplay` 的进度更新和 `vTaskFeedback` 的情绪灯效可能从不同任务调用同一个 `strip`。

进度显示由 `vTaskDisplay` 计算：

```c
float progress = 1.0f - (float)state.remainingSec / state.totalSec;
feedback.updateLEDProgress(progress);
```

`updateLEDProgress()` 内部行为：

- `progress` 被限制到 0.0 到 1.0
- 点亮数量为 `round(progress * LED_COUNT)`
- 未点亮 LED 显示弱待机光 `Color(2, 2, 2)`
- 前半段使用绿色 `Color(0, 64, 0)`
- 中段使用琥珀色 `Color(48, 20, 0)`
- 末段使用红色 `Color(64, 0, 0)`

情绪灯效：

- `"happy"`：整环绿色，亮度升到 `LED_BRIGHTNESS_EFFECT` 300ms，再回到 `LED_BRIGHTNESS_IDLE`
- `"alert"`：整环红色闪烁 3 次

### 6.4 舵机

舵机使用 ESP32 Arduino 3.x 原生 LEDC PWM，当前由 `ENABLE_SERVO true` 启用。这样避免 `ESP32Servo::attach()` 在当前环境中卡住。

```c
ledcAttach(SERVO_PIN, 50, 14);
// 500us ~ 2400us 脉宽映射到 0 ~ 180 度
ledcWrite(SERVO_PIN, duty);
```

启动日志会打印舵机 PWM 参数和 attach 结果。`servoTailWag()` 会在 120 度和 60 度之间摆动 3 次，最后回到 90 度。

---

## 7. Storage 持久化

持久化使用 ESP32 `Preferences`：

```c
const char *Storage::NAMESPACE = "tomaclock";
const char *Storage::KEY_COMPLETED = "completed";
```

行为：

- `storage.begin()` 以读写模式打开命名空间
- 启动时 `pomodoro.loadCompleted(storage.loadCompleted())`
- 每次检测到专注完成数增加时，`storage.saveCompleted(currentState.completedCount)`
- 数据类型为 `uint8_t` / `UChar`，范围 0 到 255

---

## 8. LCD 与宠物模块状态

`Display.h/.cpp` 和 `Pet.h/.cpp` 仍保留完整源码，但当前入口没有启用 LCD。

如果重新启用 LCD，需要至少恢复：

```c
#include <TFT_eSPI.h>
#include "Display.h"

Display display;
display.begin();
display.render(state);
```

同时需要恢复 `config.h` 中 LCD 引脚定义，并确保 `TFT_eSPI/User_Setup.h` 与实际 ST7789 接线一致。

### 8.1 Display 模块保留行为

`Display::render()` 当前实现为全屏刷新：

1. 清屏为黑色
2. 更新宠物状态
3. 在 `Y=60` 居中绘制 96x96 像素宠物
4. 绘制倒计时
5. 绘制进度条
6. 绘制模式文字和 `Done` 计数

保留布局：

```text
00:00:30

[96x96 宠物]

Focus / Break / Long Break
[TFT 进度条]
Done: N
```

注意：TFT 进度条源码使用 `remainingSec / totalSec`，因此显示的是剩余比例；WS2812 进度环使用 `1 - remainingSec / totalSec`，显示的是已完成比例。

### 8.2 Pet 模块保留行为

宠物精灵为 16x16 像素，`PET_SCALE=6` 后显示为 96x96。每个状态 3 帧，每 500ms 切帧：

| 状态 | 触发条件 | 动画 |
|------|----------|------|
| `PET_FOCUS` | 专注模式运行中 | 戴眼镜看书 |
| `PET_BREAK` | 专注模式未运行，或短休息 | 开心/玩耍 |
| `PET_SLEEP` | 长休息 | 睡觉 |
| `PET_SAD` | `wasAbandoned=true` | 哭泣/缩起来 |
| `PET_HAPPY` | `justCompleted` 上升沿后 5 秒内 | 开心跳跃 |

颜色索引：

| 索引 | 含义 | RGB565 |
|------|------|--------|
| 0 | 透明 | 跳过绘制 |
| 1 | 黑色 | `0x0000` |
| 2 | 身体黄 | `0xFBE4` |
| 3 | 白色 | `0xFFFF` |
| 4 | 粉色 | `0xF81F` |

---

## 9. 依赖库

| 库 | 当前用途 | 说明 |
|----|----------|------|
| `Adafruit_NeoPixel` | WS2812 LED 环 | 当前活动路径使用 |
| `Preferences` | NVS 存储 | ESP32 Arduino 核心内置 |
| `FreeRTOS` | 任务与队列 | ESP32 Arduino 核心内置 |
| `TFT_eSPI` | LCD UI 与宠物绘制 | 入口未启用，但 `Display.cpp` 仍在工程中，编译时仍需要库 |

如果恢复 ST7789 LCD，需要在 `TFT_eSPI/User_Setup.h` 中配置驱动、尺寸和 SPI 引脚，例如：

```c
#define ST7789_DRIVER
#define TFT_WIDTH  240
#define TFT_HEIGHT 240
#define TFT_MOSI   11
#define TFT_SCLK   12
#define TFT_CS     10
#define TFT_DC     13
#define TFT_RST    14
#define LOAD_GLCD
```

---

## 10. 接线方案

### 当前活动外设

| ESP32 引脚 | 模块 |
|-----------|------|
| GPIO 7 | WS2812 数据 |
| GPIO 38 | EC11 CLK |
| GPIO 39 | EC11 DT |
| GPIO 40 | EC11 SW |
| GPIO 4 | 开始/暂停按键 |
| GPIO 18 | 无源蜂鸣器 |

### 当前保留但默认未启用

| ESP32 引脚 | 模块 |
|-----------|------|
| GPIO 2 | SG90 舵机 PWM |

### LCD 预留接线（当前代码中注释）

| ESP32 引脚 | ST7789 信号 |
|-----------|-------------|
| GPIO 11 | SDA / MOSI |
| GPIO 12 | SCL / CLK |
| GPIO 10 | CS |
| GPIO 13 | DC / RS |
| GPIO 14 | RST |
| GPIO 15 | BL |
| 3.3V | VCC |
| GND | GND |

---

## 11. 文件清单

```
PetPomodoro/
├── PetPomodoro.ino     # Arduino 入口、FreeRTOS 任务、串口诊断
├── config.h            # 引脚、外设开关、时长、任务配置
├── Pomodoro.h          # 番茄钟状态结构体与类声明
├── Pomodoro.cpp        # 倒计时、状态流转、模式切换
├── Input.h             # 输入事件枚举与类声明
├── Input.cpp           # EC11 编码器和按键扫描
├── Feedback.h          # 反馈事件枚举、LED/蜂鸣器/舵机类声明
├── Feedback.cpp        # Adafruit_NeoPixel、LEDC 蜂鸣器、LEDC 舵机 PWM
├── Storage.h           # Preferences 存储类声明
├── Storage.cpp         # NVS 读写封装
├── Display.h           # TFT UI 类声明（当前入口未启用）
├── Display.cpp         # TFT 布局、倒计时、进度条、宠物绘制
├── Pet.h               # 宠物精灵参数、颜色、状态枚举
└── Pet.cpp             # 5 种状态 x 3 帧像素宠物动画
```
