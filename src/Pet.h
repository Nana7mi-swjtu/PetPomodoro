#ifndef PET_H
#define PET_H

#include <Arduino.h>
#include "config.h"
#include <Adafruit_GFX.h>
#include "Pomodoro.h"

// ==================== 精灵参数 ====================
#define PET_SPRITE_W 16
#define PET_SPRITE_H 16
#define PET_SCALE    6      // 放大倍数 (16x6 = 96px)

// 颜色索引
enum PetColor {
    PC_TRANS = 0,  // 透明
    PC_BLACK,      // 外轮廓 / 瞳孔
    PC_GLOW,       // 外发光
    PC_BODY,       // 主体橘色
    PC_LIGHT,      // 亮部橘色
    PC_EYE,        // 琥珀色眼睛
    PC_PINK,       // 耳内 / 鼻子
};

// 宠物状态（与 Pomodoro 模式 + 情况对应）
enum PetState {
    PET_FOCUS,       // 专注：认真猫
    PET_BREAK,       // 休息：放松猫
    PET_SLEEP,       // 长休息：睡觉猫
    PET_SAD,         // 中途放弃：委屈猫
    PET_HAPPY,       // 完成番茄：庆祝猫
};

class Pet {
public:
    void begin();
    bool update(const PomodoroState &state);
    void draw(Adafruit_GFX &tft, int x, int y);

private:
    PetState petState;
    uint8_t currentFrame;
    uint32_t lastFrameTime;
    uint32_t happyUntil;       // happy 状态截止时间
    bool lastJustCompleted;

    static const uint32_t HAPPY_DURATION_MS = 5000;  // 开心动画持续 5 秒

    static const uint8_t FRAMES_PER_STATE = 3;

    // 精灵数据: [状态][帧][行]
    static const uint8_t sprites[5][3][16][16];

    void determineState(const PomodoroState &state);
    void advanceFrame();
};

#endif // PET_H
