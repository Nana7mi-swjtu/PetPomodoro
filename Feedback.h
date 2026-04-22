#ifndef FEEDBACK_H
#define FEEDBACK_H

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <freertos/semphr.h>
#include "config.h"

enum FeedbackEvent {
    FB_NONE,
    FB_START,          // 开始专注/休息
    FB_END,            // 结束专注/休息
    FB_COMPLETE,       // 完成专注后的庆祝效果
    FB_TIMEOUT,        // 超时提醒
    FB_ROTATE_CLICK,   // 旋钮咔嗒
};

class Feedback {
public:
    void begin();
    void processEvents();

    // 外部调用，推送事件
    void pushEvent(FeedbackEvent event);

    // 外部调用，LED 进度条
    void updateLEDProgress(float progress);

private:
    Adafruit_NeoPixel strip;
    SemaphoreHandle_t stripMutex;
    bool servoReady;

    void buzzerTone(uint32_t freq, uint32_t durationMs);
    void buzzerNoTone();
    void buzzerRest(uint32_t durationMs);
    void playNote(uint32_t freq, uint32_t durationMs, uint32_t restMs);

    void playStartSound();
    void playEndSound();
    void playCompleteSound();
    void playTimeoutSound();
    void playRotateClick();
    void updateLEDEmotion(const char *emotion);

    void servoWriteAngle(int angle);
    void servoSelfTest();
    void servoMove(int angle);
    void servoTailWag();
};

#endif // FEEDBACK_H
