#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include "config.h"
#include "Pomodoro.h"
#include "Display.h"
#include "Input.h"
#include "Feedback.h"
#include "Storage.h"

// ==================== 全局对象 ====================

Pomodoro pomodoro;
Display display;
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

// ==================== FreeRTOS 任务 ====================

void vTaskInput(void *param) {
    for (;;) {
        input.scan();
        InputEvent evt = input.getEvent();
        if (evt != EVENT_NONE) {
            xQueueSend(xInputQueue, &evt, 0);
        }
        vTaskDelay(pdMS_TO_TICKS(5));  // 5ms 扫描周期，避免漏采编码器中间状态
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

// vTaskDisplay — LCD 渲染 + WS2812 进度环更新
void vTaskDisplay(void *param) {
    for (;;) {
        PomodoroState state = pomodoro.getState();

        display.render(state);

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
    // 初始化队列
    xInputQueue = xQueueCreate(8, sizeof(InputEvent));
    xFeedbackQueue = xQueueCreate(8, sizeof(FeedbackEvent));

    // 初始化各模块
    pomodoro.begin();
    display.begin();
    input.begin();
    feedback.begin();
    storage.begin();

    // 加载存档
    pomodoro.loadCompleted(storage.loadCompleted());

    // 创建 FreeRTOS 任务
    xTaskCreatePinnedToCore(vTaskInput, "Input",
        TASK_INPUT_STACK, NULL, TASK_INPUT_PRIORITY, &hTaskInput, 0);

    xTaskCreatePinnedToCore(vTaskPomodoro, "Pomodoro",
        TASK_POMODORO_STACK, NULL, TASK_POMODORO_PRIORITY, &hTaskPomodoro, 0);

    xTaskCreatePinnedToCore(vTaskDisplay, "Display",
        TASK_DISPLAY_STACK, NULL, TASK_DISPLAY_PRIORITY, &hTaskDisplay, 1);

    xTaskCreatePinnedToCore(vTaskFeedback, "Feedback",
        TASK_FEEDBACK_STACK, NULL, TASK_FEEDBACK_PRIORITY, &hTaskFeedback, 0);
}

void loop() {
    delay(50);
}
