// GATT field names follow pylamarzocco 2.6.0. No machine controls.
#include <Arduino.h>
#ifdef SHOTFACE_175C
#include "waveshare.h"
#else
#include <M5Unified.h>
#endif
#include <NimBLEDevice.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <atomic>
#include "packet.h"

namespace {
using Characteristic = NimBLERemoteCharacteristic;
constexpr char READ[] = "0a0b7847-e12b-09a8-b04b-8e0922a9abab";
constexpr char PAIR[] = "0c0b7847-e12b-09a8-b04b-8e0922a9abab";
constexpr char AUTH[] = "0d0b7847-e12b-09a8-b04b-8e0922a9abab";
constexpr char EVENTS[] = "0e0b7847-e12b-09a8-b04b-8e0922a9abab";

struct Message {
    uint32_t when;
    char text[516];
};
QueueHandle_t updates;
std::atomic<bool> skipReplay{false};
NimBLEClient* client;
Preferences prefs;
Dashboard panel;
Timer& timer = panel.timer;
String status = "Unpaired";
float &coffee = panel.coffee, &steam = panel.steam;
bool &standby = panel.standby, &clockView = panel.clockView, &inspect = panel.inspect;
bool fahrenheit = false;
Preferences design;
uint8_t finish = 0;

#ifndef SHOTFACE_175C
bool clockValid = false;
M5Canvas screen(&M5.Display);
#endif

void send(const char* text, size_t n) {
    Message msg{};
    if (n >= sizeof(msg.text)) return;
    msg.when = millis();
    memcpy(msg.text, text, n);
    xQueueSend(updates, &msg, 0);
}

void link(const char* label) {
    Serial.println(label);
    send(label, strlen(label));
}

void notify(Characteristic*, uint8_t* bytes, size_t n, bool) {
    // First subscription packet may replay a previous extraction.
    if (!skipReplay.exchange(false)) send((const char*)bytes, n);
}

Characteristic* findChar(const char* uuid) {
    for (auto service : client->getServices()) {
        if (auto result = service->getCharacteristic(uuid)) return result;
    }
    return nullptr;
}

bool readMode(Characteristic* reader) {
    if (!reader || !reader->writeValue("machineMode", sizeof("machineMode"), true)) return false;
    auto mode = reader->readValue();
    JsonDocument json;
    if (deserializeJson(json, mode.c_str()) || !json.is<const char*>()) return false;
    const char* name = json.as<const char*>();
    if (strcmp(name,"StandBy") && strcmp(name,"BrewingMode") && strcmp(name,"EcoMode")) return false;
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "{\"MachineMode\":\"%s\"}", name);
    send(buffer, strlen(buffer));
    return true;
}

// The BLE worker alone owns the connection. Rendering and touch never block
// on a scan, reconnect, subscription or machine read.
bool connectMicra(const String& address, bool pairing) {
    auto scan = NimBLEDevice::getScan();
    scan->setActiveScan(true);
    auto results = scan->getResults(4500);
    const NimBLEAdvertisedDevice* selected = nullptr;
    for (int i=0; i<results.getCount(); ++i) {
        auto device = results.getDevice(i);
        String name(device->getName().c_str());
        String id(device->getAddress().toString().c_str());
        if (!name.startsWith("MICRA") && !name.startsWith("LINEA")) continue;
        if (!address.length()) Serial.printf("%s  %s\n", name.c_str(), id.c_str());
        else if (id.equalsIgnoreCase(address)) selected = device;
    }
    if (!address.length()) { Serial.println("Scan complete"); return false; }
    if (!selected || !client->connect(selected)) { link("Offline"); return false; }
    String token;
    if (pairing) {
        auto pairingChar = findChar(PAIR);
        if (pairingChar) token = pairingChar->readValue().c_str();
    } else token = prefs.getString("key");
    auto auth = findChar(AUTH);
    if (!auth || !token.length() || !auth->writeValue(token.c_str(),token.length(),true)) {
        link("Check pairing");
        return false;
    }
    bool accepted = false;
    for (int i=0; i<10 && !accepted; ++i) {
        if (i) delay(50);
        auto reply = auth->readValue();
        accepted = reply.length() == 1 && reply[0] == 1;
    }
    if (!accepted) { link("Pair again"); return false; }
    auto stream = findChar(EVENTS);
    if (!stream) { link("No shot counter"); return false; }
    skipReplay = true;
    if (!stream->subscribe(true,notify)) { link("Subscribe failed"); return false; }
    if (pairing) {
        prefs.putString("key",token);
        prefs.putString("address",address);
    }
    link("Bluetooth");
    return true;
}

void bluetooth(void*) {
    NimBLEDevice::init("Shotface");
    NimBLEDevice::setMTU(517);
    client = NimBLEDevice::createClient();
    client->setConnectTimeout(7000);
    prefs.begin("shotface", false);
    String saved = prefs.getString("address");
    uint32_t retry = millis(), poll = 0;
    int failures = 0;
    bool connected = false;
    Characteristic* reader = nullptr;
    while (true) {
        String command;
        if (Serial.available()) {
            command = Serial.readStringUntil('\n');
            command.trim();
        }
#ifdef SHOTFACE_175C
        if (wave::configure(command)) continue;
#endif
        if (command == "forget") {
            prefs.clear();
            ESP.restart();
        }
        if (command.startsWith("time ")) send(command.c_str(),command.length());
        if (connected && !client->isConnected()) {
            connected = false;
            link("Offline");
            retry = millis()+3000;
        }
        if (command == "scan" && !connected) connectMicra("",false);
        bool pair = command.startsWith("pair ") && command.length() == 22;
        if (pair && connected) Serial.println("Send forget before pairing again");
        if (!connected && (pair || (saved.length() && failures < 3 && int32_t(millis()-retry)>=0))) {
            connected = connectMicra(pair ? command.substring(5) : saved, pair);
            if (connected) {
                saved = prefs.getString("address");
                failures = 0;
                reader = findChar(READ);
                poll = millis();
            } else {
                if (client->isConnected()) { client->disconnect(); delay(350); ++failures; }
                retry = millis()+7000;
            }
        }
        if (connected && reader && int32_t(millis()-poll)>=0) {
            readMode(reader);
            poll = millis()+30000;
        }
        delay(40);
    }
}

void apply(const Message& m) {
    if (!strncmp(m.text,"time ",5)) {
#ifdef SHOTFACE_175C
        if (wave::wall.set(m.text+5,esp_timer_get_time()/1000000))
            Serial.println("Clock set");
#else
        int h, min, s;
        if (sscanf(m.text+5,"%d:%d:%d",&h,&min,&s)==3 &&
            h>=0 && h<24 && min>=0 && min<60 && s>=0 && s<60) {
            M5.Rtc.setTime(m5::rtc_time_t(h,min,s));
            clockValid = true;
            Serial.println("Clock set");
        }
#endif
        return;
    }
    if (m.text[0]!='{' && m.text[0]!=' ' && m.text[0]!='\n') {
        if (status != m.text) inspect = clockView = false;
        status = m.text;
        if (status!="Bluetooth") {
            standby = true;
            timer.cancelAuto();
            coffee = steam = NAN;
        }
        return;
    }
    JsonDocument j;
    if (deserializeJson(j,m.text)) return;
    panel.accept(j,m.when);
}

bool showClock() {
    return !timer.automatic && !timer.manual && !timer.cleaning && (clockView || (standby && !inspect));
}

#ifndef SHOTFACE_175C
constexpr uint32_t ink=0x212529, crimson=0xd0223c, dim=0x555b60, line=0xcbd0d3;
constexpr uint32_t finishes[] = {0xffffff,0xbad8e4,crimson,0xf9de58,0xc1c5c7,ink};
void label(String text,int x,int y,uint32_t color=ink,float scale=1) {
    screen.setFont(&fonts::Font2);
    screen.setTextSize(scale);
    screen.setTextColor(color);
    screen.drawString(text,x,y);
}

String temp(float c) {
    if (!isfinite(c)) return "--";
    return String(fahrenheit ? c*1.8f+32 : c,1)+(fahrenheit?" F":" C");
}
void draw(uint32_t now) {
    screen.fillScreen(showClock() ? ink : 0xffffffU);
    screen.setTextDatum(middle_center);
    auto t=M5.Rtc.getTime();
    char clock[12]="--:--";
    if (clockValid) snprintf(clock,sizeof(clock),"%02d:%02d",t.hours,t.minutes);
    if (showClock()) {
        if (M5.Display.getBrightness()!=40) M5.Display.setBrightness(40);
        label("S H O T F A C E",160,33,line);
        screen.setFont(&fonts::Font7);
        screen.setTextSize(1.6);
        screen.setTextColor(0xffffffU);
        screen.drawString(clock,160,109);
        label(status=="Bluetooth" ? (standby ? "Standby" : "Bluetooth") : status,160,184,0xffffffU,1.25);
        label(clockValid ? "Tap for timer" : "Set clock via USB",160,215,line);
    } else {
        if (M5.Display.getBrightness()!=145) M5.Display.setBrightness(145);
        uint32_t title=(finish==2 || finish==5) ? 0xffffffU : ink;
        screen.fillRect(0,0,320,31,finishes[finish]);
        label("shotface",48,15,title,1.4);
        label(status,166,15,title);
        label(clock,278,15,title,1.15);
        screen.fillCircle(99,15,2,finish==2 ? title : crimson);
        screen.drawFastHLine(13,31,294,line);
        // 270 degree sweep. The perimeter hand stays clear of the digits.
        auto ms=timer.cleaning ? 0U : timer.value(now);
        float seconds = min(60.0f,ms*0.001f);
        for (int i=0;i<=60;i++) {
            float a=(4.5f*i-135)*DEG_TO_RAD;
            int r=i%10==0 ? 68 : i%5==0 ? 72 : 74;
            float x=sinf(a), y=-cosf(a);
            screen.drawLine(160+r*x,116+r*y,160+78*x,116+78*y,dim);
        }
        float a=(seconds*4.5f-135)*DEG_TO_RAD;
        float x=sinf(a), y=-cosf(a);
        screen.fillTriangle(160+63*x-2*y,116+63*y+2*x,160+63*x+2*y,116+63*y-2*x,
                            160+82*x,116+82*y,crimson);
        if (seconds>0)
            screen.fillArc(160,116,81,79,135,135+seconds*4.5f,crimson);
        label(timer.cleaning?"BACKFLUSH":timer.automatic?"BREWING":timer.manual?"MANUAL":
              timer.manualResult?"MANUAL RESULT":timer.lastShot?"LAST SHOT":"SHOT TIMER",160,76,ink);
        String number=timer.cleaning ? "--" : String(ms/1000.0f,1);
        screen.setFont(&fonts::Font7);
        screen.setTextSize(number.length()>5 ? 0.65 : number.length()>4 ? 0.89 : 1.1);
        screen.setTextColor(ink);
        screen.drawString(number,160,118);
        label("0",92,172,dim);
        label("60",228,172,dim);
        label("SECONDS",160,160,dim);
        screen.drawFastHLine(13,183,294,line);
        label("COFFEE",80,195,dim);
        label("STEAM",240,195,dim);
        label(temp(coffee),80,219,ink,1.5);
        label(temp(steam),240,219,ink,1.5);
    }
    screen.pushSprite(0,0);
}
#else
void updateRound(uint32_t now,bool changed) {
    static uint32_t lastFrame=0, activity=0;
    static int lastMinute=-2, lastDay=-1;
    static bool first=true, wasClock=false, wasDim=false, wasBlank=false;
    bool clock=showClock();
    bool running=timer.automatic || timer.manual || timer.cleaning;
    bool sleeping=clock && wave::blankIdle && now-activity>=900000;
    auto action=wave::pressed(clock,now);
    if (action!=dial::None) {
        changed=true;
        activity=now;
        if (!sleeping) {
            switch (action) {
                case dial::Inspect: inspect=true; clockView=false; break;
                case dial::ChangeFinish:
                    finish=(finish+1)%6;
                    design.putUChar("finish",finish);
                    break;
                case dial::ShowClock:
                    if (!running) { clockView=true; inspect=false; }
                    break;
                case dial::ToggleUnits: fahrenheit=!fahrenheit; break;
                case dial::TapTimer: timer.tap(now); break;
                default: break;
            }
        }
    }
    clock=showClock();
    running=timer.automatic || timer.manual || timer.cleaning;
    if (running || clock!=wasClock || first) activity=now;
    bool dim=now-activity>=90000;
    bool blank=clock && wave::blankIdle && now-activity>=900000;
    tm local{};
    bool hasDate;
    int minute=wave::wall.read(time(nullptr),esp_timer_get_time()/1000000,local,hasDate);
    int day=hasDate ? local.tm_year*366+local.tm_yday : -1;
    if (!first && clock==wasClock && wasDim==dim && wasBlank==blank && minute==lastMinute && day==lastDay) {
        if (running && now-lastFrame<100) return;
        if (!running && !changed) return;
    }
    first=false;
    lastFrame=now; lastMinute=minute; wasClock=clock; wasDim=dim; wasBlank=blank;
    lastDay=day;
    char timeText[12]="--:--", dateText[32]={};
    if (clock && hasDate) WallClock::formatDate(dateText,local);
    if (minute>=0) snprintf(timeText,sizeof(timeText),"%02d:%02d",minute/60,minute%60);
    const char *state=status=="Bluetooth" ? (standby ? "Standby" : "Bluetooth") : status.c_str();
    wave::present({timeText,state,clock,fahrenheit,finish,minute<0 ? now/60000 : unsigned(minute),
                   coffee,steam,timer.value(now),timer.cleaning,timer.automatic,timer.manual,
                   timer.manualResult!=0,timer.lastShot!=0,dateText},blank,dim);
}
#endif
} // namespace

void setup() {
#ifdef SHOTFACE_175C
    Serial.begin(115200);
    wave::begin();
#else
    M5.begin();
    Serial.begin(115200);
#endif
    design.begin("appearance",false);
    finish = design.getUChar("finish",0)%6;
    Serial.setTimeout(500);
#ifndef SHOTFACE_175C
    clockValid = M5.Rtc.isEnabled() && !M5.Rtc.getVoltLow();
    screen.setPsram(true);
    screen.createSprite(320,240);
#endif
    updates = xQueueCreate(16,sizeof(Message));
    xTaskCreate(bluetooth,"micra",10240,nullptr,1,nullptr);
}

void loop() {
#ifndef SHOTFACE_175C
    static uint32_t previous = 0;
    M5.update();
#endif
    Message m;
    bool changed=false;
    while (xQueueReceive(updates,&m,0)) { apply(m); changed=true; }
    uint32_t now=millis();
    bool active=timer.automatic || timer.cleaning;
    timer.expire(now);
    if (active && !timer.automatic && !timer.cleaning) changed=true;
#ifdef SHOTFACE_175C
    updateRound(now,changed);
#else
    auto touch=M5.Touch.getDetail();
    if (touch.wasPressed() && touch.y < 240) {
        changed=true;
        if (showClock()) { inspect=true; clockView=false; }
        else if (touch.y<40 && touch.x<100) {
            finish = (finish+1)%6;
            design.putUChar("finish",finish);
        }
        else if (touch.y<40 && !timer.manual && !timer.automatic) { clockView=true; inspect=false; }
        else if (touch.y>=175) fahrenheit=!fahrenheit;
        else timer.tap(now);
    }
    if (changed || now-previous>=(timer.manual||timer.automatic?50:500)) {
        draw(now);
        previous=now;
    }
#endif
    delay(8);
}
