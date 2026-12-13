#pragma once
#include <ArduinoJson.h>
#include <cmath>
#include <strings.h>
#include "timer.h"

struct Dashboard {
    Timer timer;
    float coffee = NAN, steam = NAN;
    bool standby = true, clockView = false, inspect = false;

    void accept(const JsonDocument& j, uint32_t when) {
        if (j["MachineMode"].is<const char*>()) {
            bool off = j["MachineMode"] == "StandBy";
            if (off != standby) inspect = clockView = false;
            standby = off;
            if (off) {
                timer.cancelAuto();
                coffee = steam = NAN;
            }
        }
        if (!j["CoffeeBoiler1UpdateTemperature"].isNull()) coffee = j["CoffeeBoiler1UpdateTemperature"].as<float>();
        if (!j["SteamBoilerUpdateTemperature"].isNull()) steam = j["SteamBoilerUpdateTemperature"].as<float>();
        auto flag = [](JsonVariantConst value, bool yes) {
            if (value.is<bool>()) return value.as<bool>() == yes;
            if (value.is<int>()) return value.as<int>() == int(yes);
            return value.is<const char*>() && !strcasecmp(value.as<const char*>(),yes ? "true" : "false");
        };
        bool start = !j["BrewingStartedGroup1DoseIndex"].isNull();
        bool flush = !j["FlushStoppedGroup1Time"].isNull() || !j["FlushStoppedGroup1DoseIndex"].isNull();
        bool stop = !j["BrewingStoppedGroup1Time"].isNull() || !j["BrewingStoppedGroup1DoseIndex"].isNull()
            || !j["BrewingStoppedGroup1StopType"].isNull() || !j["BrewingStoppedGroup1StopReason"].isNull()
            || flag(j["BrewingUpdateGroup1Ev"],false);
        if (flush || stop) {
            float seconds = j["BrewingStoppedGroup1Time"].as<float>();
            timer.stop(!flush && seconds>0 && seconds<3600 ? lroundf(1000*seconds) : 0);
        } else if (flag(j["BrewingUpdateGroup1Backflush"],true)) {
            timer.backflush(when);
            standby = clockView = false;
        } else if (start || (!timer.cleaning && !j["BrewingUpdateGroup1Time"].isNull())) {
            float seconds = j["BrewingUpdateGroup1Time"].as<float>();
            timer.brew(when, seconds>0 && seconds<3600 ? lroundf(1000*seconds) : 0, start);
            standby = inspect = clockView = false;
        }
    }
};
