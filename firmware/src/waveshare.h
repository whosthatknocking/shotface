#pragma once
#include <Arduino_GFX_Library.h>
#include <TouchDrvCSTXXX.hpp>
#include <Wire.h>
#include <WiFi.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_timer.h>
#include "dial.h"

namespace wave {
// ESP32-S3-Touch-AMOLED-1.75C, Waveshare 05_LVGL_Widgets pin map.
// QSPI CS, clock, data 0..3. The glass starts at RAM column 6.
Arduino_ESP32QSPI bus(12,38,4,5,6,7);
Arduino_CO5300 display(&bus,1,0,466,466,6,0,0,0);
TouchDrvCST92xx touch;
bool touchReady=false;
extern const uint8_t font[] asm("_binary_font_bin_start");
dial::Canvas canvas{nullptr,font};
Preferences settings;
int64_t base=-1;
bool blankIdle=false;

void network(const char *config) {
    JsonDocument j;
    if (deserializeJson(j,config)) return;
    String ssid=j["ssid"] | "", password=j["password"] | "", tz=j["tz"] | "";
    if (!ssid.length() || ssid.length()>32 || password.length()>63 || !tz.length() || tz.length()>90) return;
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid.c_str(),password.c_str());
    configTzTime(tz.c_str(),"pool.ntp.org","time.google.com");
}

void begin() {
    Wire.begin(15,14);
    touch.setPins(2,11);
    touchReady=touch.begin(Wire,0x5a,15,14);
    if (touchReady) {
        touch.setMaxCoordinates(466,466);
        touch.setMirrorXY(true,true);
    } else Serial.println("Touch unavailable");
    canvas.pixels=static_cast<uint16_t*>(ps_malloc(dial::size*dial::size*2));
    if (!canvas.pixels || !display.begin()) {
        for (;;) { Serial.println("Check 1.75C display and PSRAM"); delay(2000); }
    }
    display.fillScreen(0);
    display.setBrightness(40);
    settings.begin("clock",false);
    blankIdle=settings.getBool("blank",false);
    if (settings.isKey("wifi")) network(settings.getString("wifi").c_str());
}

// Called on the BLE worker, separately from the UI. Apply new network settings
// on reboot so the pairing helper can finish before the radio changes mode.
bool configure(const String &cmd) {
    if (cmd.startsWith("network ")) {
        if (cmd.length()<=512 && settings.putString("wifi",cmd.substring(8)))
            Serial.println("Network saved. Restart to apply.");
        else Serial.println("Network settings rejected");
    } else if (cmd=="no-network") {
        settings.remove("wifi");
        Serial.println("Network removed. Restart to apply.");
    } else if (cmd=="sleep on" || cmd=="sleep off") {
        settings.putBool("blank",cmd=="sleep on");
        Serial.println("Sleep saved. Restart to apply.");
    } else return false;
    return true;
}

void setClock(int h,int m,int s) {
    base=86400+3600*h+60*m+s-esp_timer_get_time()/1000000;
}

int minuteOfDay() {
    time_t utc=time(nullptr);
    if (utc>=1704067200) {
        struct tm local;
        localtime_r(&utc,&local);
        return local.tm_hour*60+local.tm_min;
    }
    if (base==-1) return -1;
    return ((base+esp_timer_get_time()/1000000)%86400)/60;
}

dial::Action pressed(bool clock,uint32_t now) {
    static bool down=false;
    static uint32_t last=0;
    if (!touchReady) return dial::None;
    int16_t x[10]={},y[10]={};
    if (!touch.getPoint(x,y,1)) {
        if (now-last>120) down=false;
        return dial::None;
    }
    last=now;
    if (down) return dial::None;
    down=true;
    return dial::hit(x[0],y[0],clock);
}

void present(const dial::View &view,bool blank,bool dim) {
    static int brightness=-1;
    int next=blank ? 0 : view.clock ? 32 : dim ? 54 : 150;
    if (blank && brightness==0) return;
    if (blank) display.fillScreen(0);
    else {
        canvas.render(view);
        display.draw16bitRGBBitmap(0,0,canvas.pixels,dial::size,dial::size);
    }
    if (brightness!=next) display.setBrightness(next);
    brightness=next;
}
} // namespace wave
