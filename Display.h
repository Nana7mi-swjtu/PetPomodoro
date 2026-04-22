#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>
#include <TFT_eSPI.h>
#include "Pomodoro.h"
#include "Pet.h"

class Display {
public:
    void begin();
    void render(const PomodoroState &state);

private:
    TFT_eSPI tft;
    Pet pet;

    void drawCountdown(const PomodoroState &state);
    void drawProgressBar(const PomodoroState &state);
    void drawStatusText(const PomodoroState &state);
    String formatTime(uint32_t sec);
};

#endif // DISPLAY_H
