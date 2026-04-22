#ifndef POMODORO_H
#define POMODORO_H

#include <stdint.h>
#include <Arduino.h>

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
    uint8_t sessionCount;  // 当前周期内完成的番茄数
    bool wasAbandoned;     // 专注中途中断（宠物伤心）
    bool justCompleted;    // 刚完成番茄（宠物开心）
};

class Pomodoro {
public:
    void begin();
    void tick();                        // 每秒调用
    PomodoroState getState();

    // 用户操作
    void startPause();
    void reset();
    void adjustDuration(int deltaSec);  // 调节时长
    void skip();                        // 跳过当前阶段
    void notifySessionComplete();       // 完成一轮番茄

    void loadCompleted(uint8_t count);  // 加载存档

private:
    PomodoroState state;
    uint32_t durationSec;  // 可自定义的当前模式时长

    void switchMode(PomodoroMode mode);
    void onComplete();     // 当前计时完成
};

#endif // POMODORO_H
