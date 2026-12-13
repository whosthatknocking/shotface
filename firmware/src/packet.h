#pragma once
#include <ArduinoJson.h>
#include <cmath>
#include <cstdlib>
#include <strings.h>
#include "timer.h"

struct Dashboard {
    Timer timer;
    float coffee = NAN, steam = NAN;
    bool standby = true, clockView = false, inspect = false, modeKnown = false;
    // Time and valve state can be separate notifications, in either order.
    bool valve = false, pending = false, discardResult = false;
    uint32_t valveAt = 0, pendingAt = 0, elapsed = 0;

    bool running() const { return timer.manual || timer.automatic || timer.cleaning; }
    bool showClock() const { return !running() && (clockView || (standby && !inspect)); }

    void offline() {
        modeKnown = valve = pending = false;
        standby = true;
        timer.cancelAuto();
        coffee = steam = NAN;
    }

    static float number(JsonVariantConst field) {
        if (field.is<float>()) return field.as<float>();
        if (!field.is<const char*>()) return NAN;
        const char *s=field.as<const char*>();
        char *end;
        float value=strtof(s,&end);
        return end!=s && !*end ? value : NAN;
    }

    void accept(const JsonDocument& j, uint32_t when) {
        bool off = j["MachineMode"] == "StandBy";
        if (off || j["MachineMode"]=="BrewingMode" || j["MachineMode"]=="EcoMode") {
            if (off != standby) inspect = clockView = false;
            if (off) offline();
            modeKnown = true;
            standby = off;
        }
        if (off) return;
        if (!standby || !modeKnown) {
            float c=number(j["CoffeeBoiler1UpdateTemperature"]);
            float s=number(j["SteamBoilerUpdateTemperature"]);
            if (c>=-50 && c<=250) coffee=c;
            if (s>=-50 && s<=250) steam=s;
        }
        auto flag = [](JsonVariantConst value, bool yes) {
            if (value.is<bool>()) return value.as<bool>() == yes;
            if (value.is<int>()) return value.as<int>() == int(yes);
            return value.is<const char*>() && (!strcasecmp(value.as<const char*>(),yes ? "true" : "false")
                    || !strcmp(value.as<const char*>(),yes ? "1" : "0"));
        };
        bool start = !j["BrewingStartedGroup1DoseIndex"].isNull();
        bool flush = !j["FlushStoppedGroup1Time"].isNull() || !j["FlushStoppedGroup1DoseIndex"].isNull();
        bool stop = !j["BrewingStoppedGroup1Time"].isNull() || !j["BrewingStoppedGroup1DoseIndex"].isNull()
            || !j["BrewingStoppedGroup1StopType"].isNull() || !j["BrewingStoppedGroup1StopReason"].isNull()
            || flag(j["BrewingUpdateGroup1Ev"],false);
        if (flush || stop) {
            float seconds = number(j["BrewingStoppedGroup1Time"]);
            discardResult |= flush || timer.cleaning;
            timer.stop(!discardResult && seconds>0 && seconds<3600 ? lroundf(1000*seconds) : 0);
            pending=valve=false;
            return;
        }
        if (start) pending=valve=false;
        if (flag(j["BrewingUpdateGroup1Backflush"],true)) {
            timer.backflush(when);
            discardResult=true;
            pending=valve=false;
        } else {
            float seconds = number(j["BrewingUpdateGroup1Time"]);
            bool tick=seconds>=0 && seconds<3600;
            if (!start && timer.cleaning) {
                if (tick) timer.lastUpdate=when;
                return;
            }
            if (tick) {
                pending=true;
                pendingAt=when;
                elapsed=lroundf(1000*seconds);
            }
            bool opened=flag(j["BrewingUpdateGroup1Ev"],true);
            if (opened) { valve=true; valveAt=when; }
            if (!start && !(tick && timer.automatic) &&
                !((tick || opened) && pending && valve && when-pendingAt<=8000 && when-valveAt<=8000)) return;
            timer.brew(when,pending ? elapsed+(when-pendingAt) : 0,start);
            pending=valve=discardResult=false;
        }
        modeKnown=true;
        standby=inspect=clockView=false;
    }
};
