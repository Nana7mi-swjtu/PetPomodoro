#include "Storage.h"

const char *Storage::NAMESPACE = "tomaclock";
const char *Storage::KEY_COMPLETED = "completed";

void Storage::begin() {
    prefs.begin(NAMESPACE, false); // false = 读写模式
}

void Storage::saveCompleted(uint8_t count) {
    prefs.putUChar(KEY_COMPLETED, count);
}

uint8_t Storage::loadCompleted() {
    return prefs.getUChar(KEY_COMPLETED, 0);
}
