#include "Input.h"
#include "config.h"

namespace {

// 四相编码器状态转移表，非法跳变和抖动返回 0。
// 状态编码: bit1=CLK, bit0=DT
constexpr int8_t kEncoderTransitionTable[16] = {
    0, -1,  1,  0,
    1,  0,  0, -1,
   -1,  0,  0,  1,
    0,  1, -1,  0
};

static uint8_t readEncoderState() {
    return static_cast<uint8_t>((digitalRead(EC11_CLK) << 1) |
                                 digitalRead(EC11_DT));
}

} // namespace

void Input::begin() {
    pinMode(EC11_CLK, INPUT_PULLUP);
    pinMode(EC11_DT, INPUT_PULLUP);
    pinMode(EC11_SW, INPUT_PULLUP);
    pinMode(BTN_PIN, INPUT_PULLUP);

    lastEncoderState = readEncoderState();
    encoderDeltaAccum = 0;
    lastBtnState = digitalRead(BTN_PIN);
    lastKnobSwState = digitalRead(EC11_SW);

    pendingEvent = EVENT_NONE;

    for (int i = 0; i < 4; i++) {
        lastDebounceTime[i] = 0;
    }
}

void Input::scan() {
    // EC11 旋转检测: 采用四相状态机，只在完整步进完成后发出方向事件。
    uint8_t encoderState = readEncoderState();
    if (encoderState != lastEncoderState) {
        uint8_t transition = static_cast<uint8_t>((lastEncoderState << 2) | encoderState);
        int8_t step = kEncoderTransitionTable[transition];

        if (step != 0) {
            encoderDeltaAccum += step;

            // EC11 常见静止位是 CLK=HIGH, DT=HIGH，对应 0b11。
            // 原有逻辑中 11->10->00->01->11 被判定为“右转”，这里保持相同语义。
            if (encoderState == 0b11) {
                if (encoderDeltaAccum <= -4) {
                    pendingEvent = EVENT_ROTATE_RIGHT;
                    encoderDeltaAccum = 0;
                } else if (encoderDeltaAccum >= 4) {
                    pendingEvent = EVENT_ROTATE_LEFT;
                    encoderDeltaAccum = 0;
                } else {
                    // 回到卡点但没形成完整步进，视为抖动，丢弃残留量。
                    encoderDeltaAccum = 0;
                }
            }
        } else if (encoderState == 0b11) {
            // 非法跳变后回到稳定卡点，也清空残留状态。
            encoderDeltaAccum = 0;
        }

        lastEncoderState = encoderState;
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
