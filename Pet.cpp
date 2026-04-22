#include "Pet.h"
#include "config.h"

// ==================== 颜色映射 / 质感绘制 ====================

namespace {

// 当前屏幕上自定义 RGB565 颜色有红蓝互换现象，这里直接补偿。
static uint16_t rgb565SwapRB(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((b & 0xF8) << 8) |
                                 ((g & 0xFC) << 3) |
                                 (r >> 3));
}

static uint16_t shade565(uint16_t color, uint8_t scale) {
    uint8_t r = static_cast<uint8_t>((((color >> 11) & 0x1F) * 255) / 31);
    uint8_t g = static_cast<uint8_t>((((color >> 5) & 0x3F) * 255) / 63);
    uint8_t b = static_cast<uint8_t>(((color & 0x1F) * 255) / 31);

    r = static_cast<uint8_t>((static_cast<uint16_t>(r) * scale) / 255);
    g = static_cast<uint8_t>((static_cast<uint16_t>(g) * scale) / 255);
    b = static_cast<uint8_t>((static_cast<uint16_t>(b) * scale) / 255);

    return static_cast<uint16_t>(((r & 0xF8) << 8) |
                                 ((g & 0xFC) << 3) |
                                 (b >> 3));
}

static uint16_t colorMap(PetColor c) {
    switch (c) {
        case PC_BLACK: return 0x0000;                    // 黑色
        case PC_GLOW:  return rgb565SwapRB(132, 52, 0); // 深橘发光边
        case PC_BODY:  return rgb565SwapRB(245, 132, 32);
        case PC_LIGHT: return rgb565SwapRB(255, 192, 92);
        case PC_EYE:   return rgb565SwapRB(255, 224, 110);
        case PC_PINK:  return rgb565SwapRB(255, 120, 104);
        default:       return 0;
    }
}

static void drawTexturedBlock(Adafruit_GFX &tft, int x, int y, uint16_t color) {
    if (color == 0x0000) {
        tft.fillRect(x, y, PET_SCALE, PET_SCALE, color);
        return;
    }

    uint16_t highlight = shade565(color, 255);
    uint16_t base = shade565(color, 220);
    uint16_t shadow = shade565(color, 150);

    for (int row = 0; row < PET_SCALE; row++) {
        uint16_t rowColor = ((row == 0) || (row == 3)) ? highlight
                           : ((row & 1) == 0) ? base
                                              : shadow;
        tft.drawFastHLine(x, y + row, PET_SCALE, rowColor);
    }
}

} // namespace

// ==================== 精灵数据 ====================
// 颜色码:
// '.'=透明 '#'=黑 'g'=发光边 'o'=主体橘色 'h'=亮橘高光 'e'=眼睛 'p'=粉色

#define SPX(ch) ((ch) == '#' ? PC_BLACK : \
                 (ch) == 'g' ? PC_GLOW  : \
                 (ch) == 'o' ? PC_BODY  : \
                 (ch) == 'h' ? PC_LIGHT : \
                 (ch) == 'e' ? PC_EYE   : \
                 (ch) == 'p' ? PC_PINK  : PC_TRANS)

#define S16(str) { \
    SPX((str)[0]),  SPX((str)[1]),  SPX((str)[2]),  SPX((str)[3]), \
    SPX((str)[4]),  SPX((str)[5]),  SPX((str)[6]),  SPX((str)[7]), \
    SPX((str)[8]),  SPX((str)[9]),  SPX((str)[10]), SPX((str)[11]), \
    SPX((str)[12]), SPX((str)[13]), SPX((str)[14]), SPX((str)[15])  \
}

const uint8_t Pet::sprites[5][3][16][16] = {

// ==================== PET_FOCUS (专注: 认真猫) ====================
{
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooeeooeeoogg."),
        S16(".ggooe#oo#eoogg."),
        S16(".ggooohpphhoogg."),
        S16(".gggoo####ooggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16("................"),
        S16("................"),
    },
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggoo########gg."),
        S16(".ggoohhooohhoogg"),
        S16(".ggooohpphhoogg."),
        S16(".gggoo####ooggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16("................"),
        S16("................"),
    },
    {
        S16("................"),
        S16(".....gg....gg..."),
        S16("....ggpg..gpgg.."),
        S16("...gggooooooggg."),
        S16("..gggooooooooogg"),
        S16("..ggoohhhhhhoogg"),
        S16("..ggooeeooeeoogg"),
        S16("..ggooe#oo#eoogg"),
        S16("..ggooohpphhoogg"),
        S16("..gggoo####ooggg"),
        S16("...gggooooooggg."),
        S16("....gggooooggg.."),
        S16(".....gggoogg...."),
        S16("......gggggg...."),
        S16("................"),
        S16("................"),
    },
},

// ==================== PET_BREAK (休息: 放松猫) ====================
{
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooeeooeeoogg."),
        S16(".ggoo#oooooo#gg."),
        S16(".ggooohpphhoogg."),
        S16(".gggoo#oo#ooggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16("................"),
        S16("................"),
    },
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooeeooeeoogg."),
        S16(".ggoo#oooooo#gg."),
        S16(".ggooohpphhoogg."),
        S16(".gggoo####ooggg."),
        S16("..gggo#oo#oggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16("................"),
        S16("................"),
    },
    {
        S16("................"),
        S16("...gg....gg....."),
        S16("..ggpg..gpgg...."),
        S16(".gggooooooggg..."),
        S16("gggooooooooogg.."),
        S16("ggoohhhhhhoogg.."),
        S16("ggooeeooeeoogg.."),
        S16("ggoo#oooooo#gg.."),
        S16("ggooohpphhoogg.."),
        S16("gggoo####ooggg.."),
        S16(".gggooooooggg..."),
        S16("..gggooooggg...."),
        S16("...gggoogg......"),
        S16("....gggggg......"),
        S16("................"),
        S16("................"),
    },
},

// ==================== PET_SLEEP (长休息: 睡觉猫) ====================
{
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoo########gg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooohpphhoogg."),
        S16(".ggooo####oooog."),
        S16(".gggoo....ooggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16("...........oo..."),
        S16("..........oo...."),
        S16(".........oooo..."),
    },
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoo########gg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooohpphhoogg."),
        S16(".ggooo####oooog."),
        S16(".gggoo....ooggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("...........oo..."),
        S16("..........oo...."),
        S16(".........oooo..."),
        S16("................"),
    },
    {
        S16("................"),
        S16(".....gg....gg..."),
        S16("....ggpg..gpgg.."),
        S16("...gggooooooggg."),
        S16("..gggooooooooogg"),
        S16("..ggoo########gg"),
        S16("..ggoohhhhhhoogg"),
        S16("..ggooohpphhoogg"),
        S16("..ggooo####oooog"),
        S16("..gggoo....ooggg"),
        S16("...gggooooooggg."),
        S16("....gggooooggg.."),
        S16(".....gggoogg...."),
        S16("................"),
        S16("................"),
        S16("................"),
    },
},

// ==================== PET_SAD (放弃: 委屈猫) ====================
{
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooeeooeeoogg."),
        S16(".ggooe#oo#eoogg."),
        S16(".ggooohpphhoogg."),
        S16(".gggo######oggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16("......o....o...."),
        S16(".......o..o....."),
    },
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooeeooeeoogg."),
        S16(".ggooe#oo#eoogg."),
        S16(".ggooohpphhoogg."),
        S16(".gggo######oggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16(".......o..o....."),
        S16("......o....o...."),
    },
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoo########gg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooohpphoooog."),
        S16(".ggooo####oooog."),
        S16(".gggo######oggg."),
        S16("..gggooooooggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16(".......o..o....."),
        S16("................"),
    },
},

// ==================== PET_HAPPY (完成: 庆祝猫) ====================
{
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooeeooeeoogg."),
        S16(".ggoo#o##o#oogg."),
        S16(".ggooohpphhoogg."),
        S16(".gggoo####ooggg."),
        S16("..gggo#oo#oggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16("................"),
        S16("................"),
    },
    {
        S16("................"),
        S16("....gg....gg...."),
        S16("...ggpg..gpgg..."),
        S16("..gggooooooggg.."),
        S16(".gggooooooooogg."),
        S16(".ggoohhhhhhoogg."),
        S16(".ggooeeooeeoogg."),
        S16(".ggoo#o##o#oogg."),
        S16(".ggooohpphhoogg."),
        S16(".gggo######oggg."),
        S16("..gggo#oo#oggg.."),
        S16("...gggooooggg..."),
        S16("....gggoogg....."),
        S16(".....gggggg....."),
        S16("................"),
        S16("................"),
    },
    {
        S16("................"),
        S16(".....gg....gg..."),
        S16("....ggpg..gpgg.."),
        S16("...gggooooooggg."),
        S16("..gggooooooooogg"),
        S16("..ggoohhhhhhoogg"),
        S16("..ggooeeooeeoogg"),
        S16("..ggoo#o##o#oogg"),
        S16("..ggooohpphhoogg"),
        S16("..gggoo####ooggg"),
        S16("...gggo#oo#oggg."),
        S16("....gggooooggg.."),
        S16(".....gggoogg...."),
        S16("......gggggg...."),
        S16("................"),
        S16("................"),
    },
},

}; // end sprites

#undef S16
#undef SPX

// ==================== 实现 ====================

void Pet::begin() {
    petState = PET_FOCUS;
    currentFrame = 0;
    lastFrameTime = 0;
    happyUntil = 0;
    lastJustCompleted = false;
}

bool Pet::update(const PomodoroState &state) {
    PetState previousState = petState;
    uint8_t previousFrame = currentFrame;

    determineState(state);
    advanceFrame();

    return petState != previousState || currentFrame != previousFrame;
}

void Pet::determineState(const PomodoroState &state) {
    bool justCompletedEdge = state.justCompleted && !lastJustCompleted;
    lastJustCompleted = state.justCompleted;

    // 刚完成番茄 → 开心动画（持续 5 秒）
    if (justCompletedEdge) {
        happyUntil = millis() + HAPPY_DURATION_MS;
    }

    if (millis() < happyUntil) {
        petState = PET_HAPPY;
        return;
    }

    if (state.wasAbandoned) {
        petState = PET_SAD;
        return;
    }

    switch (state.mode) {
        case MODE_FOCUS:
            petState = state.isRunning ? PET_FOCUS : PET_BREAK;
            break;
        case MODE_SHORT_BREAK:
            petState = PET_BREAK;
            break;
        case MODE_LONG_BREAK:
            petState = PET_SLEEP;
            break;
    }
}

void Pet::advanceFrame() {
    uint32_t now = millis();
    if (now - lastFrameTime < 500) return;  // 500ms 换帧
    lastFrameTime = now;
    currentFrame = (currentFrame + 1) % FRAMES_PER_STATE;
}

void Pet::draw(Adafruit_GFX &tft, int x, int y) {
    int frameIdx = currentFrame;
    const uint8_t (*sprite)[16] = sprites[petState][frameIdx];

    for (int sy = 0; sy < PET_SPRITE_H; sy++) {
        for (int sx = 0; sx < PET_SPRITE_W; sx++) {
            uint8_t colorIdx = sprite[sy][sx];
            if (colorIdx == PC_TRANS) continue;

            PetColor c = static_cast<PetColor>(colorIdx);
            uint16_t color = colorMap(c);

            drawTexturedBlock(tft,
                              x + sx * PET_SCALE,
                              y + sy * PET_SCALE,
                              color);
        }
    }
}
