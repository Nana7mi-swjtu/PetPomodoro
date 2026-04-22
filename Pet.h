#ifndef PET_H
#define PET_H

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "Pomodoro.h"

// ==================== 精灵参数 ====================
#define PET_SPRITE_W 16
#define PET_SPRITE_H 16
#define PET_SCALE    6      // 放大倍数 (16x6 = 96px)

// 颜色索引
enum PetColor {
    PC_TRANS = 0,  // 透明
    PC_BLACK,      // 轮廓 / 眼睛
    PC_BODY,       // 身体 (黄色)
    PC_WHITE,      // 眼白 / 高光
    PC_PINK,       // 腮红 / 嘴巴
};

// 宠物状态（与 Pomodoro 模式 + 情况对应）
enum PetState {
    PET_FOCUS,       // 专注：戴眼镜看书
    PET_BREAK,       // 休息：开心/玩耍
    PET_SLEEP,       // 长休息：睡觉
    PET_SAD,         // 中途放弃：哭泣
    PET_HAPPY,       // 完成番茄：开心跳跃
};

class Pet {
public:
    void begin();
    void update(const PomodoroState &state);
    void draw(TFT_eSPI &tft, int x, int y);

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
