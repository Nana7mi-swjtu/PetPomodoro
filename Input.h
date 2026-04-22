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
    int lastClkState;
    int lastDtState;
    int lastBtnState;
    int lastKnobSwState;

    // 消抖
    unsigned long lastDebounceTime[4];
    static const unsigned long DEBOUNCE_MS = 50;

    InputEvent pendingEvent;

    int readWithDebounce(int pin, int lastState, int idx);
};

#endif // INPUT_H
