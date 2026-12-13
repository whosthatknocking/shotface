#pragma once
#include <stdint.h>
#include "packet.h"
#include "dial.h"

namespace controls {
enum class Gesture { None, Single, Double, Hold };

// Sample both GPIOs without blocking BLE or drawing. Arm only after a stable
// release, so a key held while powering up cannot generate an action.
struct Button {
    bool armed=false, raw=false, down=false, held=false, waiting=false;
    uint32_t edge=0, pressed=0, released=0;
    Gesture poll(bool input,uint32_t now) {
        if (input!=raw) {
            raw=input;
            edge=now;
            // A slow redraw can span the single-click deadline. A later
            // second press must still begin its own gesture.
            if (input && waiting && now-released>320) {
                waiting=false;
                return Gesture::Single;
            }
        }
        if (!armed) {
            if (!input && now-edge>=25) armed=true;
            return Gesture::None;
        }
        if (raw!=down && now-edge>=25) {
            down=raw;
            if (down) { pressed=edge; held=false; }
            else if (!held) {
                if (edge-pressed>=800) { waiting=false; return Gesture::Hold; }
                if (waiting) { waiting=false; return Gesture::Double; }
                waiting=true;
                released=edge;
            }
        }
        if (down && raw && !held && now-pressed>=800) {
            held=true;
            waiting=false;
            return Gesture::Hold;
        }
        if (waiting && !raw && !down && now-released>=320) {
            waiting=false;
            return Gesture::Single;
        }
        return Gesture::None;
    }
};

struct Point { int x=-1,y=-1; };

struct Control {
    Button power,boot;
    dial::Options options;
    bool dark=false, wasAuto=false, wasClock=false;
    uint32_t activity=0;

    bool blank(const Dashboard &panel,uint32_t now) const {
        return dark || (!options.page && options.sleep && panel.showClock() && now-activity>=900000);
    }
    int brightness(const Dashboard &panel,int minute,uint32_t now) const {
        if (blank(panel,now)) return 0;
        const int levels[]={80,150,210}, clockLevels[]={18,32,50};
        bool quiet=options.night && minute>=0 && (minute<420 || minute>=1320);
        if (options.page || panel.running()) return levels[options.level];
        if (panel.showClock()) return quiet ? 10 : clockLevels[options.level];
        if (quiet) return 32;
        return now-activity>=90000 ? 54 : levels[options.level];
    }

    void menuTouch(Point p) {
        if (p.y>=350) { options.page=p.x<dial::mid ? options.page%3+1 : 0; return; }
        if (p.y<94) return;
        int row=(p.y-94)/64;
        if (options.page==1) {
            if (row==0) options.finish=(options.finish+1)%6;
            if (row==1) options.level=(options.level+1)%3;
            if (row==2) options.fahrenheit=!options.fahrenheit;
            if (row==3) options.night=!options.night;
        } else if (options.page==2) {
            if (row==0) options.twelve=!options.twelve;
            if (row==1) options.dayFirst=!options.dayFirst;
            if (row==2) options.sleep=!options.sleep;
            if (row==3) options.page=3;
        } else if (options.page==3 && row==1 && options.configured) {
            options.wifi=!options.wifi;
        }
    }

    bool update(Dashboard &panel,uint32_t now,bool pwrDown,bool bootDown,Point p) {
        bool automatic=panel.timer.automatic || panel.timer.cleaning;
        bool transition=automatic!=wasAuto;
        wasAuto=automatic;
        if (transition) { power=Button{}; boot=Button{}; }
        if (automatic) { options.page=0; dark=false; }
        if (wasClock!=panel.showClock() || panel.running()) activity=now;
        wasClock=panel.showClock();
        auto a=power.poll(pwrDown,now), b=boot.poll(bootDown,now);
        bool touch=dial::hit(p.x,p.y,false)!=dial::None;
        bool asleep=blank(panel,now);
        if (options.page && now-activity>=60000) { options.page=0; activity=now; return true; }
        if (!touch && (a==Gesture::None || a==Gesture::Hold) && b==Gesture::None)
            return transition;
        activity=now;
        if (asleep) {
            dark=false;
            if (a!=Gesture::Double && b!=Gesture::Double && b!=Gesture::Hold) return true;
        }
        if (a==Gesture::Double) options.level=(options.level+1)%3;
        else if (a==Gesture::Single) {
            if (!panel.running()) { options.page=0; dark=true; }
        } else if (b==Gesture::Hold && !panel.running()) {
            options.page=options.page ? 0 : 1;
        } else if (b==Gesture::Single && options.page) options.page=0;
        else if (b==Gesture::Double && !automatic) {
            options.page=0;
            panel.inspect=true;
            panel.clockView=false;
            panel.timer.tap(now);
        } else if (b==Gesture::Single && !panel.running()) {
            panel.inspect=panel.showClock();
            panel.clockView=!panel.inspect;
        } else if (touch && options.page) menuTouch(p);
        else if (touch) {
            switch (dial::hit(p.x,p.y,panel.showClock())) {
                case dial::Inspect: panel.inspect=true; panel.clockView=false; break;
                case dial::ChangeFinish: options.finish=(options.finish+1)%6; break;
                case dial::ShowClock:
                    if (!panel.running()) { panel.clockView=true; panel.inspect=false; }
                    break;
                case dial::ToggleUnits: options.fahrenheit=!options.fahrenheit; break;
                case dial::TapTimer: panel.timer.tap(now); break;
                default: break;
            }
        }
        wasClock=panel.showClock();
        return true;
    }
};
} // namespace controls
