#include "Feedback.h"
#include "config.h"

extern void logDebug(const char *fmt, ...);

// ==================== LEDC buzzer (ESP32 Arduino 3.x API) ====================

static const uint8_t BUZZER_LEDC_RESOLUTION = 10;
static const uint32_t BUZZER_LEDC_INITIAL_FREQ = 440;
static const uint32_t BUZZER_LEDC_MAX_DUTY = (1UL << BUZZER_LEDC_RESOLUTION) - 1;
static const uint32_t BUZZER_LEDC_DUTY = BUZZER_LEDC_MAX_DUTY / 2;

static const uint8_t SERVO_LEDC_RESOLUTION = 14;
static const uint32_t SERVO_LEDC_FREQ = 50;
static const uint32_t SERVO_LEDC_MAX_DUTY = (1UL << SERVO_LEDC_RESOLUTION) - 1;
static const uint32_t SERVO_PERIOD_US = 20000;
static const uint32_t SERVO_MIN_PULSE_US = 500;
static const uint32_t SERVO_MAX_PULSE_US = 2400;

void Feedback::buzzerTone(uint32_t freq, uint32_t durationMs) {
    if (!ENABLE_BUZZER) return;
    if (freq == 0) return;

    ledcChangeFrequency(BUZZER_PIN, freq, BUZZER_LEDC_RESOLUTION);
    ledcWrite(BUZZER_PIN, BUZZER_LEDC_DUTY);
    vTaskDelay(pdMS_TO_TICKS(durationMs));
}

void Feedback::buzzerNoTone() {
    if (!ENABLE_BUZZER) return;
    ledcWrite(BUZZER_PIN, 0);
}

void Feedback::buzzerRest(uint32_t durationMs) {
    buzzerNoTone();
    vTaskDelay(pdMS_TO_TICKS(durationMs));
}

void Feedback::playNote(uint32_t freq, uint32_t durationMs, uint32_t restMs) {
    buzzerTone(freq, durationMs);
    buzzerRest(restMs);
}

// ==================== Init ====================

void Feedback::begin() {
    servoReady = false;

    // WS2812 (Adafruit_NeoPixel, RMT driver)
    stripMutex = xSemaphoreCreateMutex();
    logDebug("[feedback] mutex=%s", stripMutex != NULL ? "ok" : "fail");

    if (ENABLE_LED_RING) {
        logDebug("[feedback] led ctor");
        strip = Adafruit_NeoPixel(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
        logDebug("[feedback] led begin");
        strip.begin();
        logDebug("[feedback] led clear");
        strip.show();               // clear buffer
        strip.setBrightness(LED_BRIGHTNESS_IDLE);
        logDebug("[feedback] led ready");
    } else {
        logDebug("[feedback] led skipped");
    }

    // Buzzer pin
    if (ENABLE_BUZZER) {
        logDebug("[feedback] buzzer attach");
        bool buzzerAttached = ledcAttach(BUZZER_PIN,
                                         BUZZER_LEDC_INITIAL_FREQ,
                                         BUZZER_LEDC_RESOLUTION);
        ledcWrite(BUZZER_PIN, 0);
        logDebug("[feedback] buzzer %s", buzzerAttached ? "ready" : "attach failed");
    } else {
        logDebug("[feedback] buzzer skipped");
    }

    // Servo (native LEDC PWM, ESP32 Arduino 3.x API)
    if (ENABLE_SERVO) {
        logDebug("[feedback] servo attach pin=%u freq=%u res=%u",
                 static_cast<unsigned>(SERVO_PIN),
                 static_cast<unsigned>(SERVO_LEDC_FREQ),
                 static_cast<unsigned>(SERVO_LEDC_RESOLUTION));
        servoReady = ledcAttach(SERVO_PIN, SERVO_LEDC_FREQ, SERVO_LEDC_RESOLUTION);
        logDebug("[feedback] servo %s", servoReady ? "attached" : "attach failed");

        if (servoReady) {
            logDebug("[feedback] servo center");
            servoWriteAngle(90);
            vTaskDelay(pdMS_TO_TICKS(300));

            if (SERVO_SELF_TEST_ON_BOOT) {
                servoSelfTest();
            }

            logDebug("[feedback] servo ready");
        }
    } else {
        logDebug("[feedback] servo skipped");
    }
}

// ==================== Event handling ====================

void Feedback::processEvents() {
    // deprecated: events go through FreeRTOS queue -> pushEvent()
}

void Feedback::pushEvent(FeedbackEvent event) {
    switch (event) {
        case FB_START:
            playStartSound();
            break;
        case FB_END:
            playEndSound();
            break;
        case FB_COMPLETE:
            playCompleteSound();
            if (ENABLE_LED_RING) {
                updateLEDEmotion("happy");
            }
            if (ENABLE_SERVO) {
                servoTailWag();
            }
            break;
        case FB_TIMEOUT:
            playTimeoutSound();
            if (ENABLE_LED_RING) {
                updateLEDEmotion("alert");
            }
            break;
        case FB_ROTATE_CLICK:
            playRotateClick();
            break;
        default:
            break;
    }
}

// ==================== Buzzer sounds ====================

void Feedback::playStartSound() {
    playNote(523, 70, 25);   // C5
    playNote(659, 70, 25);   // E5
    playNote(784, 120, 0);   // G5
    buzzerNoTone();
}

void Feedback::playEndSound() {
    playNote(784, 70, 30);   // G5
    playNote(659, 70, 30);   // E5
    playNote(523, 120, 0);   // C5
    buzzerNoTone();
}

void Feedback::playCompleteSound() {
    playNote(523, 80, 25);   // C5
    playNote(659, 80, 25);   // E5
    playNote(784, 80, 25);   // G5
    playNote(1047, 180, 35); // C6
    playNote(784, 80, 20);   // G5
    playNote(1047, 220, 0);  // C6
    buzzerNoTone();
}

void Feedback::playTimeoutSound() {
    playNote(440, 180, 90);
    playNote(440, 180, 90);
    playNote(330, 280, 0);
    buzzerNoTone();
}

void Feedback::playRotateClick() {
    playNote(1200, 25, 0);
    buzzerNoTone();
}

// ==================== WS2812 ====================

void Feedback::updateLEDProgress(float progress) {
    if (!ENABLE_LED_RING) return;
    progress = constrain(progress, 0.0f, 1.0f);
    if (stripMutex != NULL) {
        xSemaphoreTake(stripMutex, portMAX_DELAY);
    }

    // progress: 0.0 = start, 1.0 = complete
    int litCount = round(progress * LED_COUNT);
    for (int i = 0; i < LED_COUNT; i++) {
        if (i < litCount) {
            float ratio = (float)i / LED_COUNT;
            if (ratio < 0.5f) {
                strip.setPixelColor(i, strip.Color(0, 64, 0));
            } else if (ratio < 0.8f) {
                strip.setPixelColor(i, strip.Color(48, 20, 0));
            } else {
                strip.setPixelColor(i, strip.Color(64, 0, 0));
            }
        } else {
            strip.setPixelColor(i, strip.Color(2, 2, 2));  // dim standby
        }
    }
    strip.show();

    if (stripMutex != NULL) {
        xSemaphoreGive(stripMutex);
    }
}

void Feedback::updateLEDEmotion(const char *emotion) {
    if (!ENABLE_LED_RING) return;
    if (stripMutex != NULL) {
        xSemaphoreTake(stripMutex, portMAX_DELAY);
    }

    if (strcmp(emotion, "happy") == 0) {
        // Happy: green breathe
        for (int i = 0; i < LED_COUNT; i++) {
            strip.setPixelColor(i, strip.Color(0, 48, 0));
        }
        strip.setBrightness(LED_BRIGHTNESS_EFFECT);
        strip.show();
        vTaskDelay(pdMS_TO_TICKS(300));
        strip.setBrightness(LED_BRIGHTNESS_IDLE);
        strip.show();
    } else if (strcmp(emotion, "alert") == 0) {
        // Alert: red blink
        for (int blink = 0; blink < 3; blink++) {
            for (int i = 0; i < LED_COUNT; i++) {
                strip.setPixelColor(i, strip.Color(48, 0, 0));
            }
            strip.setBrightness(LED_BRIGHTNESS_EFFECT);
            strip.show();
            vTaskDelay(pdMS_TO_TICKS(150));
            for (int i = 0; i < LED_COUNT; i++) {
                strip.setPixelColor(i, strip.Color(0, 0, 0));
            }
            strip.show();
            vTaskDelay(pdMS_TO_TICKS(150));
        }
    }
    strip.setBrightness(LED_BRIGHTNESS_IDLE);
    strip.show();

    if (stripMutex != NULL) {
        xSemaphoreGive(stripMutex);
    }
}

// ==================== Servo ====================

void Feedback::servoWriteAngle(int angle) {
    angle = constrain(angle, 0, 180);
    uint32_t pulseUs = map(angle, 0, 180, SERVO_MIN_PULSE_US, SERVO_MAX_PULSE_US);
    uint32_t duty = (pulseUs * SERVO_LEDC_MAX_DUTY + SERVO_PERIOD_US / 2) / SERVO_PERIOD_US;
    ledcWrite(SERVO_PIN, duty);
}

void Feedback::servoSelfTest() {
    if (!ENABLE_SERVO || !servoReady) return;
    logDebug("[feedback] servo self-test");
    servoMove(60);
    servoMove(120);
    servoMove(90);
}

void Feedback::servoMove(int angle) {
    if (!ENABLE_SERVO || !servoReady) return;
    servoWriteAngle(angle);
    vTaskDelay(pdMS_TO_TICKS(200));
}

void Feedback::servoTailWag() {
    if (!ENABLE_SERVO || !servoReady) return;
    // Tail wag: swing left-right 3 times
    for (int i = 0; i < 3; i++) {
        servoWriteAngle(120);
        vTaskDelay(pdMS_TO_TICKS(100));
        servoWriteAngle(60);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    servoWriteAngle(90);  // back to center
}
