#include <Arduino.h>
// #include <TFT_eSPI.h>  // LCD 暂时未接线，已注释
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <stdarg.h>
#include "config.h"
#include "Pomodoro.h"
// #include "Display.h"    // LCD 暂时未接线，已注释
#include "Input.h"
#include "Feedback.h"
#include "Storage.h"

// ==================== 全局对象 ====================

Pomodoro pomodoro;
// Display display;  // LCD 暂时未接线，已注释
Input input;
Feedback feedback;
Storage storage;

// ==================== FreeRTOS 任务句柄 ====================

TaskHandle_t hTaskDisplay = NULL;
TaskHandle_t hTaskInput = NULL;
TaskHandle_t hTaskFeedback = NULL;
TaskHandle_t hTaskPomodoro = NULL;

// ==================== FreeRTOS 队列 ====================

QueueHandle_t xInputQueue = NULL;      // Input → Pomodoro
QueueHandle_t xFeedbackQueue = NULL;   // Pomodoro → Feedback

// ==================== 调试日志 ====================

void logDebug(const char *fmt, ...) {
    char buf[192];

    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    Serial.println(buf);
    Serial0.println(buf);
}

const char *taskStateName(eTaskState state) {
    switch (state) {
        case eRunning:   return "Running";
        case eReady:     return "Ready";
        case eBlocked:   return "Blocked";
        case eSuspended: return "Suspended";
        case eDeleted:   return "Deleted";
        default:         return "Unknown";
    }
}

// ==================== FreeRTOS 任务 ====================

void vTaskInput(void *param) {
    for (;;) {
        input.scan();
        InputEvent evt = input.getEvent();
        if (evt != EVENT_NONE) {
            xQueueSend(xInputQueue, &evt, 0);
        }
        vTaskDelay(pdMS_TO_TICKS(20));  // 20ms 扫描周期
    }
}

void vTaskPomodoro(void *param) {
    InputEvent evt;
    FeedbackEvent fbEvt = FB_NONE;
    PomodoroState previousState = pomodoro.getState();
    uint32_t lastTickMs = millis();

    for (;;) {
        // 优先清空输入队列，避免旋钮和按键积压。
        while (xQueueReceive(xInputQueue, &evt, 0) == pdTRUE) {
            PomodoroState currentState = pomodoro.getState();
            switch (evt) {
                case EVENT_BTN_PRESS:
                    pomodoro.startPause();
                    break;
                case EVENT_ROTATE_LEFT:
                    if (!currentState.isRunning) {
                        pomodoro.adjustDuration(-60);  // -1min
                    } else {
                        pomodoro.skip();  // 运行中旋转 = 跳过
                    }
                    break;
                case EVENT_ROTATE_RIGHT:
                    if (!currentState.isRunning) {
                        pomodoro.adjustDuration(60);   // +1min
                    } else {
                        pomodoro.skip();  // 运行中旋转 = 跳过
                    }
                    break;
                case EVENT_KNOB_PRESS:
                    if (!currentState.isRunning) {
                        pomodoro.reset();
                    }
                    break;
                default:
                    break;
            }
        }

        uint32_t now = millis();
        PomodoroState currentState = pomodoro.getState();

        if (currentState.isRunning) {
            if (!previousState.isRunning) {
                // 刚开始/恢复时重新对齐秒表，避免暂停后立刻连跳。
                lastTickMs = now;
            }
            while (currentState.isRunning && now - lastTickMs >= 1000) {
                pomodoro.tick();
                lastTickMs += 1000;
                currentState = pomodoro.getState();
                now = millis();
            }
        } else {
            lastTickMs = now;
        }

        currentState = pomodoro.getState();

        bool phaseStarted = !previousState.isRunning &&
                            currentState.isRunning &&
                            currentState.remainingSec == currentState.totalSec;
        bool phaseEnded = currentState.mode != previousState.mode;
        bool focusCompleted = currentState.completedCount > previousState.completedCount;

        if (phaseStarted) {
            fbEvt = FB_START;
            xQueueSend(xFeedbackQueue, &fbEvt, 0);
        }

        if (phaseEnded && !focusCompleted) {
            fbEvt = FB_END;
            xQueueSend(xFeedbackQueue, &fbEvt, 0);
        }

        if (focusCompleted) {
            storage.saveCompleted(currentState.completedCount);
            fbEvt = FB_COMPLETE;
            xQueueSend(xFeedbackQueue, &fbEvt, 0);
        }

        previousState = currentState;

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

// vTaskDisplay — 用串口打印状态日志（替代 LCD 渲染）
void vTaskDisplay(void *param) {
    for (;;) {
        PomodoroState state = pomodoro.getState();

        // WS2812 进度条实时更新
        if (state.totalSec > 0) {
            float progress = 1.0f - (float)state.remainingSec / state.totalSec;
            feedback.updateLEDProgress(progress);
        }

        vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_MS));
    }
}

void vTaskFeedback(void *param) {
    FeedbackEvent evt;
    for (;;) {
        if (xQueueReceive(xFeedbackQueue, &evt, pdMS_TO_TICKS(50)) == pdTRUE) {
            feedback.pushEvent(evt);
        }
    }
}

// ==================== Arduino 入口 ====================

void setup() {
    Serial.begin(115200);
    Serial0.begin(115200);
    delay(1000);
    logDebug("[boot] setup start");
    logDebug("[boot] free heap: %u", ESP.getFreeHeap());

    // 初始化队列
    xInputQueue = xQueueCreate(8, sizeof(InputEvent));
    xFeedbackQueue = xQueueCreate(8, sizeof(FeedbackEvent));
    logDebug("[boot] queues: input=%s feedback=%s",
        xInputQueue != NULL ? "ok" : "fail",
        xFeedbackQueue != NULL ? "ok" : "fail");

    // 初始化各模块
    logDebug("[boot] pomodoro.begin()");
    pomodoro.begin();
    logDebug("[boot] input.begin()");
    // display.begin();  // LCD 暂时未接线，已注释
    input.begin();
    logDebug("[boot] feedback.begin()");
    feedback.begin();
    logDebug("[boot] storage.begin()");
    storage.begin();
    logDebug("[boot] modules ready");

    // 加载存档
    pomodoro.loadCompleted(storage.loadCompleted());
    logDebug("[boot] saved completed=%u", pomodoro.getState().completedCount);

    // 创建 FreeRTOS 任务
    BaseType_t rInput = xTaskCreatePinnedToCore(vTaskInput, "Input",
        TASK_INPUT_STACK, NULL, TASK_INPUT_PRIORITY, &hTaskInput, 0);

    BaseType_t rPomodoro = xTaskCreatePinnedToCore(vTaskPomodoro, "Pomodoro",
        TASK_POMODORO_STACK, NULL, TASK_POMODORO_PRIORITY, &hTaskPomodoro, 0);

    BaseType_t rDisplay = xTaskCreatePinnedToCore(vTaskDisplay, "Display",
        TASK_DISPLAY_STACK, NULL, TASK_DISPLAY_PRIORITY, &hTaskDisplay, 1);

    BaseType_t rFeedback = xTaskCreatePinnedToCore(vTaskFeedback, "Feedback",
        TASK_FEEDBACK_STACK, NULL, TASK_FEEDBACK_PRIORITY, &hTaskFeedback, 0);

    logDebug("[boot] tasks: input=%ld pomodoro=%ld display=%ld feedback=%ld",
        static_cast<long>(rInput),
        static_cast<long>(rPomodoro),
        static_cast<long>(rDisplay),
        static_cast<long>(rFeedback));
    logDebug("[boot] setup done");
}

void loop() {
    // 保持 Arduino loopTask 存活，避免 Native USB/串口后台服务被一并停掉。
    static uint32_t lastDiagMs = 0;

    uint32_t now = millis();
    if (now - lastDiagMs >= 1000) {
        lastDiagMs = now;

        PomodoroState state = pomodoro.getState();
        const char *modeStr;
        switch (state.mode) {
            case MODE_FOCUS:       modeStr = "Focus"; break;
            case MODE_SHORT_BREAK: modeStr = "ShortBreak"; break;
            case MODE_LONG_BREAK:  modeStr = "LongBreak"; break;
            default:               modeStr = ""; break;
        }

        uint32_t sec = state.remainingSec;
        uint32_t h = sec / 3600;
        uint32_t m = (sec % 3600) / 60;
        uint32_t s = sec % 60;

        logDebug("[loop] task handles: input=%s pomodoro=%s display=%s feedback=%s",
            hTaskInput != NULL ? "set" : "null",
            hTaskPomodoro != NULL ? "set" : "null",
            hTaskDisplay != NULL ? "set" : "null",
            hTaskFeedback != NULL ? "set" : "null");

        logDebug("[%s] %02u:%02u:%02u | running=%d | done=%d | session=%d",
            modeStr, h, m, s, state.isRunning,
            state.completedCount, state.sessionCount);

        if (hTaskInput != NULL) {
            logDebug("[loop] Input state=%s stack=%u",
                taskStateName(eTaskGetState(hTaskInput)),
                uxTaskGetStackHighWaterMark(hTaskInput));
        }

        if (hTaskPomodoro != NULL) {
            logDebug("[loop] Pomodoro state=%s stack=%u",
                taskStateName(eTaskGetState(hTaskPomodoro)),
                uxTaskGetStackHighWaterMark(hTaskPomodoro));
        }

        if (hTaskDisplay != NULL) {
            logDebug("[loop] Display state=%s stack=%u",
                taskStateName(eTaskGetState(hTaskDisplay)),
                uxTaskGetStackHighWaterMark(hTaskDisplay));
        }

        if (hTaskFeedback != NULL) {
            logDebug("[loop] Feedback state=%s stack=%u",
                taskStateName(eTaskGetState(hTaskFeedback)),
                uxTaskGetStackHighWaterMark(hTaskFeedback));
        }
    }

    delay(50);
}
