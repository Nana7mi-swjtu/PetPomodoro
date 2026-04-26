#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>
#include <SPI.h>
#include "config.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "Pomodoro.h"
#include "Pet.h"

class PetPomodoroST7789 : public Adafruit_ST7789 {
public:
    using Adafruit_ST7789::Adafruit_ST7789;

    void initWithOffsetsAndFreq(uint16_t width, uint16_t height, uint8_t spiMode,
                                uint8_t colstart, uint8_t rowstart,
                                uint32_t spiFrequency);
};

class Display {
public:
    Display();
    void begin();
    void render(const PomodoroState &state);

private:
    PetPomodoroST7789 tft;
    Pet pet;
    bool ready;
    bool firstRender;
    uint32_t lastRemainingSec;
    uint32_t lastTotalSec;
    PomodoroMode lastMode;
    uint8_t lastCompletedCount;

    void initPanel(uint8_t spiMode, uint8_t colstart, uint8_t rowstart);
    void drawCountdown(const PomodoroState &state);
    void drawProgressBar(const PomodoroState &state);
    void drawStatusText(const PomodoroState &state);
    void drawCenteredText(const String &text, int16_t centerX, int16_t y,
                          uint8_t textSize, uint16_t color);
    String formatTime(uint32_t sec);
};

#endif // DISPLAY_H
