# 模块说明

## 1. Pomodoro（番茄钟核心）

**文件**: `Pomodoro.h`, `Pomodoro.cpp`

番茄钟状态机，管理专注/短休息/长休息的切换逻辑。

### 状态结构
```cpp
struct PomodoroState {
    uint32_t remainingSec;   // 剩余秒数
    uint32_t totalSec;       // 当前阶段总秒数
    bool isRunning;          // 是否运行中
    PomodoroMode mode;       // FOCUS / SHORT_BREAK / LONG_BREAK
    uint8_t completedCount;  // 历史完成番茄总数
    uint8_t sessionCount;    // 当前周期内完成数
    bool wasAbandoned;       // 专注中途中断
    bool justCompleted;      // 刚完成番茄
};
```

### 用户操作
- `startPause()` — 开始/暂停
- `reset()` — 重置（仅暂停时）
- `adjustDuration(deltaSec)` — 调节时长（仅暂停时，±1min）
- `skip()` — 跳过当前阶段（运行时旋转编码器）

### 自动流转
```
FOCUS(25min) → SHORT_BREAK(5min) → FOCUS → SHORT_BREAK → FOCUS → LONG_BREAK(15min)
     ↑___________________________________________________________|
```

---

## 2. Pet（宠物精灵）

**文件**: `Pet.h`, `Pet.cpp`

LCD 上显示的 16x16 像素猫精灵，根据番茄钟状态切换动画。

### 状态映射
| 宠物状态 | 触发条件 | 动画 |
|---------|---------|------|
| PET_FOCUS | 专注中 | 认真猫（3帧） |
| PET_BREAK | 短休息 | 放松猫（3帧） |
| PET_SLEEP | 长休息 | 睡觉猫（3帧） |
| PET_SAD | 专注中途中断 | 委屈猫（3帧） |
| PET_HAPPY | 完成番茄 | 庆祝猫（3帧，持续5秒） |

### 渲染
- 原始精灵 16x16，放大 6 倍 → 96x96 像素
- 使用颜色索引表（透明/黑/发光/橘色/亮橘/琥珀/粉色）

---

## 3. Display（显示驱动）

**文件**: `Display.h`, `Display.cpp`

管理 ST7789 240x240 LCD 的渲染。

### 显示内容
- **顶部**: 宠物精灵（居中）
- **中部**: 倒计时 MM:SS
- **底部**: 进度条 + 状态文字（专注/短休/长休）

### 优化
- 脏检测：仅当 remainingSec/totalSec/mode/completedCount 变化时重绘
- 首次渲染标记，避免闪烁

---

## 4. Input（输入处理）

**文件**: `Input.h`, `Input.cpp`

处理 EC11 旋转编码器 + 独立按键。

### 事件类型
```cpp
enum InputEvent {
    EVENT_NONE,
    EVENT_ROTATE_LEFT,   // 旋钮左旋
    EVENT_ROTATE_RIGHT,  // 旋钮右旋
    EVENT_KNOB_PRESS,    // 旋钮按下
    EVENT_BTN_PRESS      // 独立按键按下
};
```

### 特性
- 5ms 扫描周期，捕获编码器中间状态
- 50ms 软件消抖
- 编码器差值累积，避免丢步

---

## 5. Feedback（多模态反馈）

**文件**: `Feedback.h`, `Feedback.cpp`

整合 LED 环、蜂鸣器、舵机的反馈输出。

### 事件类型
```cpp
enum FeedbackEvent {
    FB_NONE,
    FB_START,         // 开始音效 + LED 呼吸
    FB_END,           // 结束音效
    FB_COMPLETE,      // 完成庆祝（蜂鸣器旋律 + LED 彩虹 + 舵机摇尾）
    FB_TIMEOUT,       // 超时提醒
    FB_ROTATE_CLICK   // 旋钮咔嗒音
};
```

### LED 进度条
Display 任务实时调用 `updateLEDProgress(progress)`，与事件反馈互斥（使用 semaphore）。

### 舵机
- 使用 LEDC 驱动 SG90
- 摇尾动画：Complete 事件触发

---

## 6. Storage（持久化）

**文件**: `Storage.h`, `Storage.cpp`

使用 ESP32 Preferences (NVS) 存储完成番茄数。

### API
- `saveCompleted(count)` — 保存完成数
- `loadCompleted()` — 加载完成数

---

## 7. LogtoAuthService / LogtoDeviceFlow（认证）

**文件**: `LogtoAuthService.h/cpp`, `LogtoDeviceFlow.h/cpp`

实现 OAuth2 Device Authorization Grant（设备流）。

### 流程
1. 设备请求 device code + user code
2. 用户在手机/电脑上访问验证 URI 授权
3. 设备轮询 token endpoint
4. 获取 access token + refresh token
5. 支持 token 刷新和自动重登

### 依赖
- `Storage`：持久化 refresh token
- WiFiClientSecure / HTTPClient
