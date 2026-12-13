#pragma once
#include <Arduino_GFX_Library.h>
#include <TouchDrvCSTXXX.hpp>
#include <Wire.h>
#include <WiFi.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_timer.h>
#include "controls.h"
#include "wall_clock.h"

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
WallClock wall;
controls::Control controlsUI;
dial::Battery battery;
constexpr int bootPin=0, powerPin=3;

// AXP2101 status and gauge only. Do not change power rails or charging.
int pmic(uint8_t reg) {
    Wire.beginTransmission(0x34);
    Wire.write(reg);
    if (Wire.endTransmission(false)!=0 || Wire.requestFrom(uint8_t(0x34),size_t(1))!=1) return -1;
    return Wire.read();
}

bool sampleBattery(uint32_t now) {
    static uint32_t last=0;
    static bool first=true;
    if (!first && now-last<30000) return false;
    last=now; first=false;
    int status=pmic(0x00);
    bool present=status>=0 && (status&8);
    int direction=present ? pmic(0x01) : -1;
    int level=present ? pmic(0xa4) : -1;
    auto next=dial::Battery::decode(status,direction,level);
    bool changed=next.percent!=battery.percent || next.present!=battery.present ||
                 next.known!=battery.known || next.charging!=battery.charging;
    battery=next;
    return changed;
}

bool parseNetwork(const char *config,JsonDocument &j) {
    if (deserializeJson(j,config)) return false;
    size_t ssid=j["ssid"].as<JsonString>().size(), tz=j["tz"].as<JsonString>().size();
    return ssid && ssid<=32 && tz && tz<=90 && j["password"].is<const char*>()
        && j["password"].as<JsonString>().size()<=63;
}

void network(const char *config) {
    JsonDocument j;
    if (!parseNetwork(config,j)) return;
    String ssid=j["ssid"] | "", password=j["password"] | "", tz=j["tz"] | "";
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid.c_str(),password.c_str());
    configTzTime(tz.c_str(),"pool.ntp.org","time.google.com");
}

void begin() {
    // Sense only. Leave BOOT strapping and the PMIC long hold intact.
    pinMode(bootPin,INPUT_PULLUP);
    pinMode(powerPin,INPUT);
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
    auto &o=controlsUI.options;
    o.sleep=settings.getBool("blank",false);
    o.configured=settings.isKey("wifi");
    o.wifi=o.configured && settings.getBool("enabled",true);
    if (o.wifi) network(settings.getString("wifi").c_str());
}

// Called on the BLE worker, separately from the UI. Apply new network settings
// on reboot so the pairing helper can finish before the radio changes mode.
bool configure(const String &cmd) {
    if (cmd.startsWith("network ")) {
        JsonDocument j;
        if (cmd.length()<=512 && parseNetwork(cmd.c_str()+8,j)
            && settings.putString("wifi",cmd.substring(8)) && settings.putBool("enabled",true))
            Serial.println("Network saved. Restart to apply.");
        else Serial.println("Network settings rejected");
    } else if (cmd=="no-network") {
        if (!settings.isKey("wifi") || settings.remove("wifi"))
            Serial.println("Network removed. Restart to apply.");
        else Serial.println("Network settings rejected");
    } else if (cmd=="sleep on" || cmd=="sleep off") {
        if (settings.putBool("blank",cmd=="sleep on")) Serial.println("Sleep saved. Restart to apply.");
        else Serial.println("Sleep settings rejected");
    } else return false;
    return true;
}

controls::Point pressed(uint32_t now) {
    static bool down=false;
    static uint32_t last=0;
    if (!touchReady) return {};
    int16_t x[10]={},y[10]={};
    if (!touch.getPoint(x,y,1)) {
        if (now-last>120) down=false;
        return {};
    }
    last=now;
    if (down) return {};
    down=true;
    return {x[0],y[0]};
}

void loadOptions(Preferences &prefs) {
    auto &o=controlsUI.options;
    o.finish=prefs.getUChar("finish",0)%6;
    o.level=prefs.getUChar("level",1)%3;
    o.fahrenheit=prefs.getBool("fahrenheit",false);
    o.night=prefs.getBool("night",false);
    o.twelve=prefs.getBool("twelve",false);
    o.dayFirst=prefs.getBool("dayFirst",false);
}

void saveChanges(Preferences &prefs,const dial::Options &old) {
    auto &o=controlsUI.options;
    if (o.finish!=old.finish) prefs.putUChar("finish",o.finish);
    if (o.level!=old.level) prefs.putUChar("level",o.level);
    if (o.fahrenheit!=old.fahrenheit) prefs.putBool("fahrenheit",o.fahrenheit);
    if (o.night!=old.night) prefs.putBool("night",o.night);
    if (o.twelve!=old.twelve) prefs.putBool("twelve",o.twelve);
    if (o.dayFirst!=old.dayFirst) prefs.putBool("dayFirst",o.dayFirst);
    if (o.sleep!=old.sleep) settings.putBool("blank",o.sleep);
    if (o.wifi!=old.wifi) {
        settings.putBool("enabled",o.wifi);
        if (o.wifi) network(settings.getString("wifi").c_str());
        else WiFi.mode(WIFI_OFF);
    }
}

void present(const dial::View &view,const char *link,int next) {
    static int brightness=-1;
    bool blank=next==0;
    if (blank && brightness==0) return;
    if (blank) display.fillScreen(0);
    else {
        if (controlsUI.options.page) canvas.menu(controlsUI.options,link,battery);
        else canvas.render(view);
        display.draw16bitRGBBitmap(0,0,canvas.pixels,dial::size,dial::size);
    }
    if (brightness!=next) display.setBrightness(next);
    brightness=next;
}
} // namespace wave
