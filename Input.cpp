#include "Input.h"
#include "config.h"

void Input::begin() {
    pinMode(EC11_CLK, INPUT_PULLUP);
    pinMode(EC11_DT, INPUT_PULLUP);
    pinMode(EC11_SW, INPUT_PULLUP);
    pinMode(BTN_PIN, INPUT_PULLUP);

    lastClkState = digitalRead(EC11_CLK);
    lastDtState = digitalRead(EC11_DT);
    lastBtnState = digitalRead(BTN_PIN);
    lastKnobSwState = digitalRead(EC11_SW);

    pendingEvent = EVENT_NONE;

    for (int i = 0; i < 4; i++) {
        lastDebounceTime[i] = 0;
    }
}

void Input::scan() {
    // EC11 旋转检测
    int clkState = digitalRead(EC11_CLK);
    if (clkState != lastClkState && millis() - lastDebounceTime[0] > DEBOUNCE_MS) {
        if (clkState == LOW) {  // 下降沿
            int dtState = digitalRead(EC11_DT);
            pendingEvent = (dtState == LOW) ? EVENT_ROTATE_RIGHT : EVENT_ROTATE_LEFT;
        }
        lastClkState = clkState;
        lastDebounceTime[0] = millis();
    }

    // EC11 按键
    int knobSwState = digitalRead(EC11_SW);
    if (knobSwState != lastKnobSwState && millis() - lastDebounceTime[2] > DEBOUNCE_MS) {
        if (knobSwState == LOW) {
            pendingEvent = EVENT_KNOB_PRESS;
        }
        lastKnobSwState = knobSwState;
        lastDebounceTime[2] = millis();
    }

    // 普通按键
    int btnState = digitalRead(BTN_PIN);
    if (btnState != lastBtnState && millis() - lastDebounceTime[3] > DEBOUNCE_MS) {
        if (btnState == LOW) {
            pendingEvent = EVENT_BTN_PRESS;
        }
        lastBtnState = btnState;
        lastDebounceTime[3] = millis();
    }
}

InputEvent Input::getEvent() {
    InputEvent event = pendingEvent;
    pendingEvent = EVENT_NONE;
    return event;
}

int Input::readWithDebounce(int pin, int lastState, int idx) {
    int reading = digitalRead(pin);
    if (reading != lastState) {
        lastDebounceTime[idx] = millis();
    }
    if (millis() - lastDebounceTime[idx] > DEBOUNCE_MS) {
        return reading;
    }
    return lastState;
}
