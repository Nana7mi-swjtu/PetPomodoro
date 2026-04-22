#ifndef STORAGE_H
#define STORAGE_H

#include <Arduino.h>
#include <Preferences.h>

class Storage {
public:
    void begin();
    void saveCompleted(uint8_t count);
    uint8_t loadCompleted();

private:
    Preferences prefs;
    static const char *NAMESPACE;
    static const char *KEY_COMPLETED;
};

#endif // STORAGE_H
