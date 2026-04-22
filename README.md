# PetPomodoro 技术说明文档

> ESP32 宠物番茄钟：当前代码版本启用 EC11 输入、番茄钟状态机、ST7789 LCD 像素宠物 UI、WS2812 进度环、蜂鸣器反馈和舵机反馈。

---

## 1. 项目架构总览

```
PetPomodoro.ino (入口)
├── config.h          - 引脚定义、外设开关、时长参数、任务参数
├── Pomodoro.h/.cpp   - 番茄钟核心逻辑（状态机 + 倒计时）
├── Input.h/.cpp      - EC11 旋钮 + 独立按键输入扫描
├── Feedback.h/.cpp   - WS2812、蜂鸣器、舵机反馈
├── Storage.h/.cpp    - Preferences 持久化存档
├── Display.h/.cpp    - Adafruit_ST7789 LCD UI
└── Pet.h/.cpp        - 16x16 像素宠物动画
```

当前 `PetPomodoro.ino` 会初始化 `Display display`。`vTaskDisplay` 同时负责 TFT 屏幕渲染和 WS2812 进度环更新。

---

## 2. 运行模型

项目基于 ESP32 Arduino + FreeRTOS。入口 `setup()` 初始化队列、模块、存档，然后创建 4 个 FreeRTOS 任务。`loop()` 仅保持空转。

### 2.1 任务与队列

| 任务名 | 核心 | 优先级 | 周期/等待 | 当前职责 |
|--------|------|--------|-----------|----------|
| `vTaskInput` | Core 0 | 3 | 5ms | 扫描 EC11 旋钮、旋钮按键、独立按键，向 `xInputQueue` 推送输入事件 |
| `vTaskPomodoro` | Core 0 | 2 | 20ms | 清空输入队列、驱动番茄钟状态机、按 1s 间隔补偿 tick、向 `xFeedbackQueue` 推送反馈事件 |
| `vTaskDisplay` | Core 1 | 2 | `DISPLAY_REFRESH_MS`，当前 100ms | 渲染 TFT UI，并根据番茄钟进度调用 `feedback.updateLEDProgress()` |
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
                         (读取状态、渲染 LCD、更新 LED 进度)
```

## 3. config.h 当前配置

### 3.1 引脚映射

LCD 引脚当前在 `config.h` 中启用：

```c
#define LCD_MOSI  11
#define LCD_SCLK  12
#define LCD_CS    10
#define LCD_DC    13
#define LCD_RST   -1
#define LCD_BL    15
#define LCD_SPI_FREQUENCY 8000000
#define LCD_SPI_MODE SPI_MODE0
#define LCD_COLSTART 0
#define LCD_ROWSTART 80
```

当前启用的外设引脚：

| ESP32 引脚 | 用途 |
|-----------|------|
| GPIO 7 | WS2812 数据 |
| GPIO 38 | EC11 CLK |
| GPIO 39 | EC11 DT |
| GPIO 40 | EC11 SW |
| GPIO 4 | 独立开始/暂停按键 |
| GPIO 2 | SG90 舵机 PWM |
| GPIO 18 | 无源蜂鸣器 |
| GPIO 11 | ST7789 MOSI |
| GPIO 12 | ST7789 SCLK |
| GPIO 10 | ST7789 CS |
| GPIO 13 | ST7789 DC |
| GPIO 15 | ST7789 BL |

### 3.2 外设开关

```c
#define ENABLE_LED_RING  true
#define ENABLE_BUZZER    true
#define ENABLE_SERVO     true
```

当前默认启用 LED 环、蜂鸣器和舵机。启动时舵机会初始化到 90 度；完成专注时执行摇尾巴动作。

### 3.3 LED 安全参数

```c
#define LED_COUNT              12
#define LED_BRIGHTNESS_IDLE    12
#define LED_BRIGHTNESS_EFFECT  24
```

亮度被限制在较低范围，适合桌面调试和降低 WS2812 供电压力。

### 3.4 番茄钟时长

当前代码使用正式番茄钟时长：

```c
#define FOCUS_DURATION_SEC      (25 * 60)
#define SHORT_BREAK_SEC         (5 * 60)
#define LONG_BREAK_SEC          (15 * 60)
#define FOCUS_SESSIONS_FOR_LONG 3
#define MIN_DURATION_SEC        60
#define MAX_DURATION_SEC        3600
```

### 3.5 FreeRTOS 任务配置

```c
#define TASK_DISPLAY_STACK   6144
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

- EC11 旋转不再使用单边沿 `CLK/DT` 判定，而是读取 `(CLK << 1) | DT` 的 2bit 状态
- 通过 4 相状态转移表过滤非法跳变和接点抖动，只累计合法顺/逆时针步进
- 仅在状态回到稳定卡点 `11` 且累计达到完整一格时发出旋转事件
- 当前映射保持原有语义：顺时针一格触发 `EVENT_ROTATE_RIGHT`，逆时针一格触发 `EVENT_ROTATE_LEFT`
- 输入任务扫描周期从 `20ms` 降为 `5ms`，避免漏采编码器中间状态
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

蜂鸣器使用 ESP32 Arduino 3.x LEDC API：初始化时只绑定一次引脚，播放时用 `ledcChangeFrequency()` 改频率。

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

`servoTailWag()` 会在 120 度和 60 度之间摆动 3 次，最后回到 90 度。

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

## 8. LCD 与宠物模块

`Display.h/.cpp` 和 `Pet.h/.cpp` 当前已接入入口文件。启动流程会调用 `display.begin()`，显示任务每 100ms 调用 `display.render(state)`。

入口中的关键调用：

```c
#include "Display.h"

Display display;
display.begin();
display.render(state);
```

`Display::begin()` 会拉高 `LCD_BL` 背光引脚，并先通过独立的 `SPIClass lcdSpi(HSPI)` 调用 `lcdSpi.begin(LCD_SCLK, -1, LCD_MOSI, LCD_CS)` 绑定 ESP32-S3 的硬件 SPI 引脚，然后通过 `Adafruit_ST7789(&lcdSpi, LCD_CS, LCD_DC, LCD_RST)` 初始化 TFT 和宠物动画。当前资料显示该模块未引出独立 `RST`，因此 `LCD_RST` 使用 `-1`。

`LCD_SPI_FREQUENCY`、`LCD_SPI_MODE`、`LCD_COLSTART`、`LCD_ROWSTART` 用来适配当前这块 ST7789 模块的 SPI 时序和显存偏移。当前固定使用 `8MHz`、`SPI_MODE0`、`rowstart=80`。

### 8.1 Display 模块行为

`Display::render()` 当前实现为全屏刷新：

1. 清屏为黑色
2. 更新宠物状态
3. 在 `Y=60` 居中绘制 96x96 像素宠物
4. 绘制倒计时
5. 绘制进度条
6. 绘制模式文字和 `Done` 计数

屏幕布局：

```text
00:00:30

[96x96 宠物]

Focus / Break / Long Break
[TFT 进度条]
Done: N
```

TFT 进度条和 WS2812 进度环都使用 `1 - remainingSec / totalSec`，显示已完成比例。

### 8.2 Pet 模块行为

宠物精灵为 16x16 像素，`PET_SCALE=6` 后显示为 96x96。当前版本的宠物主体是橘色 HUD 风猫脸：保留耳朵、眼睛、竖瞳、鼻口和外发光边，单个像素块内部再叠加横向扫描线明暗，整体更接近电子屏图标质感。每个状态 3 帧，每 500ms 切帧：

| 状态 | 触发条件 | 动画 |
|------|----------|------|
| `PET_FOCUS` | 专注模式运行中 | 认真盯视，瞳孔轻微晃动 |
| `PET_BREAK` | 专注模式未运行，或短休息 | 放松表情 |
| `PET_SLEEP` | 长休息 | 闭眼睡觉，并显示简化呼吸/Zzz 变化 |
| `PET_SAD` | `wasAbandoned=true` | 委屈表情和眼泪 |
| `PET_HAPPY` | `justCompleted` 上升沿后 5 秒内 | 开心表情，嘴部和眼睛变化更明显 |

颜色索引：

| 索引 | 含义 | RGB565 |
|------|------|--------|
| 0 | 透明 | 跳过绘制 |
| 1 | 黑色轮廓/竖瞳 | `0x0000` |
| 2 | 深橘发光边 | 运行时通过 `rgb565SwapRB(132, 52, 0)` 生成 |
| 3 | 主体橘色 | 运行时通过 `rgb565SwapRB(245, 132, 32)` 生成 |
| 4 | 亮部橘色 | 运行时通过 `rgb565SwapRB(255, 192, 92)` 生成 |
| 5 | 琥珀色眼睛 | 运行时通过 `rgb565SwapRB(255, 224, 110)` 生成 |
| 6 | 粉色耳内/鼻子 | 运行时通过 `rgb565SwapRB(255, 120, 104)` 生成 |

绘制时不会直接整块 `fillRect()` 纯色，而是先根据颜色生成高亮/基色/阴影，再按横线填充，形成类似电子屏扫描线的明暗层次。

---

## 9. 依赖库

| 库 | 当前用途 | 说明 |
|----|----------|------|
| `Adafruit_NeoPixel` | WS2812 LED 环 | 当前活动路径使用 |
| `Adafruit_ST7735 and ST7789` | ST7789 LCD 驱动 | 当前活动路径使用 |
| `Adafruit_GFX` | LCD 图形和文字绘制 | 当前活动路径使用 |
| `Preferences` | NVS 存储 | ESP32 Arduino 核心内置 |
| `FreeRTOS` | 任务与队列 | ESP32 Arduino 核心内置 |

LCD 初始化配置在 `Display.cpp` 中完成。当前使用独立的 `HSPI` 总线实例，并显式绑定项目里的自定义引脚：

```cpp
SPIClass lcdSpi(HSPI);
lcdSpi.begin(LCD_SCLK, -1, LCD_MOSI, LCD_CS);
Adafruit_ST7789 tft(&lcdSpi, LCD_CS, LCD_DC, LCD_RST);
// 初始化阶段即按 LCD_SPI_FREQUENCY 与 LCD_SPI_MODE 发送命令
// 然后根据模块设置 colstart / rowstart
```

---

## 10. 接线方案

### 当前活动外设

| ESP32 引脚 | 模块 |
|-----------|------|
| GPIO 11 | ST7789 SDA / MOSI |
| GPIO 12 | ST7789 SCL / CLK |
| GPIO 10 | ST7789 CS |
| GPIO 13 | ST7789 DC / RS |
| GPIO 15 | ST7789 BL |
| GPIO 7 | WS2812 数据 |
| GPIO 38 | EC11 CLK |
| GPIO 39 | EC11 DT |
| GPIO 40 | EC11 SW |
| GPIO 4 | 开始/暂停按键 |
| GPIO 2 | SG90 舵机 PWM |
| GPIO 18 | 无源蜂鸣器 |

### LCD 接线

资料目录 `...\\SPI154M1-240x240 - 原理图.pdf` 和 `丝印图.png` 对应的模块定义没有独立 `RST` 引脚；双排针丝印里，`BL / DC / GND / GND` 这一列对应外侧排针。按立板丝印图从左到右看，4 列分别是：`BL / CS`、`DC / SDA`、`GND / SCL`、`GND / 3V3`（前者外侧，后者内侧）。

| ESP32 引脚 | ST7789 信号 |
|-----------|-------------|
| GPIO 11 | SDA / MOSI |
| GPIO 12 | SCL / CLK |
| GPIO 10 | CS |
| GPIO 13 | DC / RS |
| GPIO 15 | BL |
| 3.3V | 3V3 |
| GND | GND |

---

## 11. 文件清单

```
PetPomodoro/
├── PetPomodoro.ino     # Arduino 入口、FreeRTOS 任务、模块初始化
├── config.h            # 引脚、外设开关、时长、任务配置
├── Pomodoro.h          # 番茄钟状态结构体与类声明
├── Pomodoro.cpp        # 倒计时、状态流转、模式切换
├── Input.h             # 输入事件枚举与类声明
├── Input.cpp           # EC11 编码器和按键扫描
├── Feedback.h          # 反馈事件枚举、LED/蜂鸣器/舵机类声明
├── Feedback.cpp        # Adafruit_NeoPixel、LEDC 蜂鸣器、LEDC 舵机 PWM
├── Storage.h           # Preferences 存储类声明
├── Storage.cpp         # NVS 读写封装
├── Display.h           # Adafruit_ST7789 UI 类声明
├── Display.cpp         # TFT 布局、倒计时、进度条、宠物绘制
├── Pet.h               # 宠物精灵参数、颜色、状态枚举
└── Pet.cpp             # 5 种状态 x 3 帧像素宠物动画
```
