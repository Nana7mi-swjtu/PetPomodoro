#include "Display.h"
#include "config.h"

namespace {

SPIClass lcdSpi(HSPI);

constexpr int16_t PET_X = (SCREEN_W - PET_SPRITE_W * PET_SCALE) / 2;
constexpr int16_t PET_Y = 60;
constexpr int16_t PET_AREA_W = PET_SPRITE_W * PET_SCALE;
constexpr int16_t PET_AREA_H = PET_SPRITE_H * PET_SCALE;

constexpr int16_t COUNTDOWN_X = 0;
constexpr int16_t COUNTDOWN_Y = 0;
constexpr int16_t COUNTDOWN_W = SCREEN_W;
constexpr int16_t COUNTDOWN_H = 52;

constexpr int16_t STATUS_X = 0;
constexpr int16_t STATUS_Y = SCREEN_H - 88;
constexpr int16_t STATUS_W = SCREEN_W;
constexpr int16_t STATUS_H = 24;

constexpr int16_t PROGRESS_X = 20;
constexpr int16_t PROGRESS_Y = SCREEN_H - 50;
constexpr int16_t PROGRESS_W = SCREEN_W - 40;
constexpr int16_t PROGRESS_H = 20;

constexpr int16_t DONE_X = 0;
constexpr int16_t DONE_Y = SCREEN_H - 28;
constexpr int16_t DONE_W = SCREEN_W;
constexpr int16_t DONE_H = 28;

static const uint8_t PROGMEM kGenericSt7789Init[] = {
    9,
    ST77XX_SWRESET,   ST_CMD_DELAY, 150,
    ST77XX_SLPOUT,    ST_CMD_DELAY, 10,
    ST77XX_COLMOD, 1 | ST_CMD_DELAY, 0x55, 10,
    ST77XX_MADCTL, 1, 0x08,
    ST77XX_CASET, 4, 0x00, 0x00, 0x00, 240,
    ST77XX_RASET, 4, 0x00, 0x00, 320 >> 8, 320 & 0xFF,
    ST77XX_INVON,     ST_CMD_DELAY, 10,
    ST77XX_NORON,     ST_CMD_DELAY, 10,
    ST77XX_DISPON,    ST_CMD_DELAY, 10
};

} // namespace

void PetPomodoroST7789::initWithOffsetsAndFreq(uint16_t width, uint16_t height,
                                               uint8_t spiMode,
                                               uint8_t colstart,
                                               uint8_t rowstart,
                                               uint32_t spiFrequency) {
    this->spiMode = spiMode;
    begin(spiFrequency);

    WIDTH = width;
    HEIGHT = height;
    _width = width;
    _height = height;
    rotation = 0;

    if (width == 240 && height == 240) {
        _rowstart = (320 - height);
        _rowstart2 = 0;
        _colstart = _colstart2 = (240 - width);
    } else if (width == 135 && height == 240) {
        _rowstart = _rowstart2 = (320 - height) / 2;
        _colstart = (240 - width + 1) / 2;
        _colstart2 = (240 - width) / 2;
    } else {
        _rowstart = _rowstart2 = (320 - height) / 2;
        _colstart = _colstart2 = (240 - width) / 2;
    }

    displayInit(kGenericSt7789Init);
    setColRowStart(colstart, rowstart);
    _colstart2 = colstart;
    _rowstart2 = rowstart;
    _xstart = _colstart;
    _ystart = _rowstart;

    uint8_t madctl = ST77XX_MADCTL_MX | ST77XX_MADCTL_MY | ST77XX_MADCTL_RGB;
    sendCommand(ST77XX_MADCTL, &madctl, 1);
}

Display::Display()
    : tft(&lcdSpi, LCD_CS, LCD_DC, LCD_RST),
      ready(false),
      firstRender(true),
      lastRemainingSec(0),
      lastTotalSec(0),
      lastMode(MODE_FOCUS),
      lastCompletedCount(0) {
}

void Display::initPanel(uint8_t spiMode, uint8_t colstart, uint8_t rowstart) {
    tft.initWithOffsetsAndFreq(SCREEN_W, SCREEN_H, spiMode, colstart, rowstart,
                               LCD_SPI_FREQUENCY);
    tft.enableSleep(false);
    tft.enableDisplay(true);
    tft.invertDisplay(false);
}

void Display::begin() {
    ready = false;

    pinMode(LCD_BL, OUTPUT);
    digitalWrite(LCD_BL, HIGH);

    lcdSpi.begin(LCD_SCLK, -1, LCD_MOSI, LCD_CS);
    pet.begin();
    initPanel(LCD_SPI_MODE, LCD_COLSTART, LCD_ROWSTART);
    tft.fillScreen(ST77XX_BLACK);
    firstRender = true;
    ready = true;
}

void Display::render(const PomodoroState &state) {
    if (!ready) return;

    bool petChanged = pet.update(state);
    bool countdownChanged = firstRender || state.remainingSec != lastRemainingSec;
    bool progressChanged = firstRender ||
                           state.remainingSec != lastRemainingSec ||
                           state.totalSec != lastTotalSec;
    bool statusChanged = firstRender || state.mode != lastMode;
    bool doneChanged = firstRender || state.completedCount != lastCompletedCount;

    if (countdownChanged) {
        tft.fillRect(COUNTDOWN_X, COUNTDOWN_Y, COUNTDOWN_W, COUNTDOWN_H, ST77XX_BLACK);
        drawCountdown(state);
    }

    if (petChanged || firstRender) {
        tft.fillRect(PET_X, PET_Y, PET_AREA_W, PET_AREA_H, ST77XX_BLACK);
        pet.draw(tft, PET_X, PET_Y);
    }

    if (progressChanged) {
        tft.fillRect(PROGRESS_X, PROGRESS_Y, PROGRESS_W, PROGRESS_H, ST77XX_BLACK);
        drawProgressBar(state);
    }

    if (statusChanged) {
        tft.fillRect(STATUS_X, STATUS_Y, STATUS_W, STATUS_H, ST77XX_BLACK);
    }

    if (doneChanged) {
        tft.fillRect(DONE_X, DONE_Y, DONE_W, DONE_H, ST77XX_BLACK);
    }

    if (statusChanged || doneChanged) {
        drawStatusText(state);
    }

    lastRemainingSec = state.remainingSec;
    lastTotalSec = state.totalSec;
    lastMode = state.mode;
    lastCompletedCount = state.completedCount;
    firstRender = false;
}

void Display::drawCountdown(const PomodoroState &state) {
    String timeStr = formatTime(state.remainingSec);
    drawCenteredText(timeStr, SCREEN_W / 2, 20, 4, ST77XX_RED);
}

void Display::drawProgressBar(const PomodoroState &state) {
    if (state.totalSec == 0) return;
    float progress = 1.0f - (float)state.remainingSec / state.totalSec;
    int barW = progress * (SCREEN_W - 40);

    tft.drawRect(20, SCREEN_H - 50, SCREEN_W - 40, 20, ST77XX_WHITE);
    if (barW > 1) {
        tft.fillRect(21, SCREEN_H - 49, barW - 1, 18, ST77XX_RED);
    }
}

void Display::drawStatusText(const PomodoroState &state) {
    const char *modeStr;
    switch (state.mode) {
        case MODE_FOCUS:       modeStr = "Focus"; break;
        case MODE_SHORT_BREAK: modeStr = "Break"; break;
        case MODE_LONG_BREAK:  modeStr = "Long Break"; break;
        default:               modeStr = ""; break;
    }

    drawCenteredText(String(modeStr), SCREEN_W / 2, SCREEN_H - 80, 2, ST77XX_WHITE);

    tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
    tft.setTextSize(2);
    tft.setCursor(20, SCREEN_H - 25);
    tft.print("Done: ");
    tft.print(state.completedCount);
}

void Display::drawCenteredText(const String &text, int16_t centerX, int16_t y,
                               uint8_t textSize, uint16_t color) {
    int16_t x1;
    int16_t y1;
    uint16_t w;
    uint16_t h;

    tft.setTextSize(textSize);
    tft.setTextColor(color, ST77XX_BLACK);
    tft.getTextBounds(text, 0, y, &x1, &y1, &w, &h);
    tft.setCursor(centerX - static_cast<int16_t>(w / 2), y);
    tft.print(text);
}

String Display::formatTime(uint32_t sec) {
    uint32_t h = sec / 3600;
    uint32_t m = (sec % 3600) / 60;
    uint32_t s = sec % 60;
    return String(h, DEC) + ":" +
           String(m < 10 ? "0" : "") + String(m, DEC) + ":" +
           String(s < 10 ? "0" : "") + String(s, DEC);
}
