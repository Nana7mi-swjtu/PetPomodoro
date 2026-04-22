#ifndef INPUT_H
#define INPUT_H

#include <Arduino.h>

enum InputEvent {
    EVENT_NONE,
    EVENT_ROTATE_LEFT,
    EVENT_ROTATE_RIGHT,
    EVENT_KNOB_PRESS,
    EVENT_BTN_PRESS
};

class Input {
public:
    void begin();
    void scan();
    InputEvent getEvent();

private:
    uint8_t lastEncoderState;
    int8_t encoderDeltaAccum;
    int lastBtnState;
    int lastKnobSwState;

    // 消抖
    unsigned long lastDebounceTime[4];
    static const unsigned long DEBOUNCE_MS = 50;

    InputEvent pendingEvent;
};

#endif // INPUT_H
