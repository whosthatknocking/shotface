#include "../firmware/src/controls.h"
#include <cassert>
using namespace controls;

int main() {
    Button b;
    assert(b.poll(true,0)==Gesture::None);
    assert(b.poll(true,1000)==Gesture::None); // held during startup
    b.poll(false,1010);
    b.poll(false,1040);
    b.poll(true,1050);
    b.poll(false,1060);
    assert(b.poll(false,1550)==Gesture::None); // bounce
    b.poll(true,UINT32_MAX-100);
    b.poll(true,UINT32_MAX-60);
    b.poll(false,UINT32_MAX-5);
    b.poll(false,30);
    assert(b.poll(false,400)==Gesture::Single);
    b.poll(true,500); b.poll(true,530); b.poll(false,600); b.poll(false,630);
    assert(b.poll(true,980)==Gesture::Single); // no sample at the deadline
    b.poll(true,1010); b.poll(false,1060); b.poll(false,1090);
    assert(b.poll(false,1400)==Gesture::Single);

    Control ui;
    Dashboard panel;
    uint32_t now=100;
    auto sample=[&](int wait,bool power=false,bool boot=false,Point p={}) {
        now+=wait;
        return ui.update(panel,now,power,boot,p);
    };
    auto tap=[&](int x,int y) { assert(sample(50,false,false,{x,y})); };
    auto press=[&](bool power,int count=1,int hold=70) {
        for (int i=0;i<count;++i) {
            sample(50,power,!power);
            sample(30,power,!power);
            sample(hold-30,power,!power);
            sample(10);
            sample(30);
        }
        sample(330);
    };
    sample(0);
    press(false);
    assert(!panel.showClock());
    press(false);
    assert(panel.showClock());
    press(true);
    assert(ui.blank(panel,now));
    tap(230,230);
    assert(panel.showClock() && !ui.blank(panel,now));
    press(true,2);
    assert(ui.options.level==2 && !ui.dark);
    press(true,1,1000);
    assert(!ui.dark && !ui.options.page);
    press(false,2);
    assert(panel.timer.manual && !panel.showClock());
    press(false);
    press(true);
    assert(panel.timer.manual && !ui.dark);
    press(false,2);
    assert(!panel.timer.manual && panel.timer.manualResult && !panel.showClock());
    press(false,1,950);
    assert(ui.options.page==1);
    tap(205,122); tap(205,181); tap(205,251); tap(205,311);
    assert(ui.options.finish==1 && ui.options.level==0 && ui.options.fahrenheit && ui.options.night);
    tap(155,391);
    assert(ui.options.page==2);
    tap(190,126); tap(190,191); tap(190,260);
    assert(ui.options.twelve && ui.options.dayFirst && ui.options.sleep);
    tap(190,315);
    assert(ui.options.page==3);
    tap(190,191); assert(!ui.options.wifi);
    ui.options.configured=true;
    tap(190,191); assert(ui.options.wifi);
    tap(305,395);
    assert(!ui.options.page);
    assert(ui.brightness(panel,1319,now)==80);
    assert(ui.brightness(panel,1320,now)==32);
    assert(ui.brightness(panel,419,now)==32);
    assert(ui.brightness(panel,420,now)==80);
    press(false);
    assert(panel.showClock() && ui.brightness(panel,23*60,now)==10);
    sample(900100);
    assert(ui.blank(panel,now));
    press(true);
    assert(!ui.blank(panel,now));
    press(false,1,900);
    sample(61000);
    assert(!ui.options.page);
    press(true);
    assert(ui.dark);
    panel.timer.brew(now,0,true);
    sample(20);
    assert(!ui.dark && !ui.options.page && !panel.showClock());
    press(false,2); press(false,1,1000); press(true);
    assert(panel.timer.automatic && !ui.options.page && !ui.dark && !panel.timer.manual);
    panel.timer.stop(30100);
    sample(50);
    press(false,1,920);
    assert(ui.options.page==1);
    panel.timer.backflush(now);
    sample(10);
    assert(!ui.options.page && !panel.showClock());
    panel.timer.stop(0);
    sample(50);
    // A queued single press must not blank the display after an automatic shot.
    sample(20,true); sample(35,true); sample(10); sample(40);
    panel.timer.brew(now,0,true);
    sample(10); panel.timer.stop(30100); sample(15); sample(400);
    assert(!ui.dark && panel.timer.lastShot==30100);
}
