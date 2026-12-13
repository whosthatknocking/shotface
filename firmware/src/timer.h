#pragma once
#include <stdint.h>

// All times are milliseconds on the MCU's wrapping monotonic clock.
struct Timer {
    uint32_t start = 0, lastUpdate = 0, lastShot = 0, manualResult = 0;
    bool automatic = false, cleaning = false, manual = false;
    void cancelAuto() { automatic = cleaning = false; }
    void brew(uint32_t now, uint32_t elapsed, bool fresh) {
        if (!automatic || fresh || elapsed > now - start) start = now - elapsed;
        lastUpdate = now;
        automatic = true;
        cleaning = manual = false;
        manualResult = 0;
    }
    void backflush(uint32_t now) {
        manual = automatic = false;
        cleaning = true;
        lastUpdate = now;
    }
    void stop(uint32_t confirmed) {
        if (confirmed && !cleaning) {
            lastShot = confirmed;
            manualResult = 0;
        }
        cancelAuto();
    }
    void tap(uint32_t now) {
        if (automatic || cleaning) return;
        if (manual) manualResult = now - start;
        else start = now;
        manual = !manual;
    }
    void expire(uint32_t now) {
        if ((automatic || cleaning) && now-lastUpdate > 8000) cancelAuto();
    }
    uint32_t value(uint32_t now) const {
        if (automatic || manual) return now - start;
        return manualResult ? manualResult : lastShot;
    }
};
