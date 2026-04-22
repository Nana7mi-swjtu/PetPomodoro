#include "Display.h"
#include "config.h"

void Display::begin() {
    tft.init();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);
    pet.begin();
}

void Display::render(const PomodoroState &state) {
    tft.fillScreen(TFT_BLACK);

    pet.update(state);
    // 宠物居中显示 (96x96 px, 居中)
    int petX = (SCREEN_W - PET_SPRITE_W * PET_SCALE) / 2;
    int petY = 60;
    pet.draw(tft, petX, petY);

    drawCountdown(state);
    drawProgressBar(state);
    drawStatusText(state);
}

void Display::drawCountdown(const PomodoroState &state) {
    String timeStr = formatTime(state.remainingSec);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setTextSize(4);
    tft.drawCentreString(timeStr.c_str(), SCREEN_W / 2, 20, 1);
}

void Display::drawProgressBar(const PomodoroState &state) {
    if (state.totalSec == 0) return;
    float progress = (float)state.remainingSec / state.totalSec;
    int barW = progress * (SCREEN_W - 40);

    tft.drawRect(20, SCREEN_H - 50, SCREEN_W - 40, 20, TFT_WHITE);
    tft.fillRect(21, SCREEN_H - 49, barW - 1, 18, TFT_RED);
}

void Display::drawStatusText(const PomodoroState &state) {
    const char *modeStr;
    switch (state.mode) {
        case MODE_FOCUS:       modeStr = "Focus"; break;
        case MODE_SHORT_BREAK: modeStr = "Break"; break;
        case MODE_LONG_BREAK:  modeStr = "Long Break"; break;
        default:               modeStr = ""; break;
    }

    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(2);
    tft.drawCentreString(modeStr, SCREEN_W / 2, SCREEN_H - 80, 1);
    tft.drawString(String("Done: ") + state.completedCount, 20, SCREEN_H - 25, 1);
}

String Display::formatTime(uint32_t sec) {
    uint32_t h = sec / 3600;
    uint32_t m = (sec % 3600) / 60;
    uint32_t s = sec % 60;
    return String(h, DEC) + ":" +
           String(m < 10 ? "0" : "") + String(m, DEC) + ":" +
           String(s < 10 ? "0" : "") + String(s, DEC);
}
