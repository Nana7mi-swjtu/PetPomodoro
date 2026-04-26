#include "Pomodoro.h"
#include "config.h"

void Pomodoro::begin() {
    state.remainingSec = FOCUS_DURATION_SEC;
    state.totalSec = FOCUS_DURATION_SEC;
    state.isRunning = false;
    state.mode = MODE_FOCUS;
    state.completedCount = 0;
    state.sessionCount = 0;
    state.wasAbandoned = false;
    state.justCompleted = false;
    durationSec = FOCUS_DURATION_SEC;
}

void Pomodoro::tick() {
    if (!state.isRunning) return;

    if (state.remainingSec > 0) {
        state.remainingSec--;
        if (state.remainingSec == 0) {
            onComplete();
        }
    } else {
        onComplete();
    }
}

void Pomodoro::startPause() {
    state.isRunning = !state.isRunning;
}

void Pomodoro::reset() {
    state.isRunning = false;
    state.remainingSec = durationSec;
    state.totalSec = durationSec;
}

void Pomodoro::adjustDuration(int deltaSec) {
    if (state.isRunning) return;  // 运行中不可调

    int32_t nextDuration = static_cast<int32_t>(durationSec) + deltaSec;
    if (nextDuration < MIN_DURATION_SEC) nextDuration = MIN_DURATION_SEC;
    if (nextDuration > MAX_DURATION_SEC) nextDuration = MAX_DURATION_SEC;
    durationSec = static_cast<uint32_t>(nextDuration);

    state.remainingSec = durationSec;
    state.totalSec = durationSec;
}

void Pomodoro::skip() {
    if (!state.isRunning) return;

    state.isRunning = false;

    if (state.mode == MODE_FOCUS) {
        // 中途放弃专注，直接进入短休息，但不计入完成数。
        switchMode(MODE_SHORT_BREAK);
        state.wasAbandoned = true;
        return;
    }

    // 跳过休息，回到专注。
    switchMode(MODE_FOCUS);
}

void Pomodoro::notifySessionComplete() {
    state.completedCount++;
}

void Pomodoro::loadCompleted(uint8_t count) {
    state.completedCount = count;
}

PomodoroState Pomodoro::getState() {
    // 注意：跨任务读取需要考虑线程安全
    return state;
}

void Pomodoro::switchMode(PomodoroMode mode) {
    state.mode = mode;
    state.wasAbandoned = false;  // 清除放弃状态
    state.justCompleted = false;  // 清除刚完成状态
    if (mode == MODE_FOCUS) {
        durationSec = FOCUS_DURATION_SEC;
    } else if (mode == MODE_SHORT_BREAK) {
        durationSec = SHORT_BREAK_SEC;
    } else {
        durationSec = LONG_BREAK_SEC;
    }
    state.remainingSec = durationSec;
    state.totalSec = durationSec;
    state.isRunning = false;
}

void Pomodoro::onComplete() {
    state.isRunning = false;

    if (state.mode == MODE_FOCUS) {
        state.completedCount++;
        state.sessionCount++;
        bool startLongBreak = state.sessionCount >= FOCUS_SESSIONS_FOR_LONG;

        // 每 N 个番茄后进入长休息
        if (startLongBreak) {
            state.sessionCount = 0;
        }

        switchMode(startLongBreak ? MODE_LONG_BREAK : MODE_SHORT_BREAK);
        state.justCompleted = true;  // 进入下一阶段后保留完成标记，供 UI/反馈观察
    } else {
        // 休息结束，回到专注（不计入完成数）
        switchMode(MODE_FOCUS);
    }
}
