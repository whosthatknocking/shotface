// Desktop build of the exact RGB565 display renderer, including font atlas.
#include "../firmware/src/dial.h"
#include "../firmware/src/wall_clock.h"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <zlib.h>

using namespace dial;
using Bytes = std::vector<uint8_t>;

static void be32(std::ostream &out,uint32_t n) {
    for (int shift=24;shift>=0;shift-=8) out.put(char(n>>shift));
}

static void chunk(std::ostream &out,const char *tag,const Bytes &payload) {
    be32(out,payload.size());
    out.write(tag,4);
    auto crc=crc32(0,reinterpret_cast<const Bytef*>(tag),4);
    if (!payload.empty()) {
        out.write(reinterpret_cast<const char*>(payload.data()),payload.size());
        crc=crc32(crc,payload.data(),payload.size());
    }
    be32(out,crc);
}

static void png(const std::string &name,const uint16_t *pixels) {
    std::ofstream out("web/faces/"+name+".png",std::ios::binary);
    out.write("\x89PNG\r\n\x1a\n",8);
    chunk(out,"IHDR",{0,0,size>>8,size&255,0,0,size>>8,size&255,8,2,0,0,0});
    Bytes raw;
    for (int y=0;y<size;++y) {
        raw.push_back(0);
        for (int x=0;x<size;++x) {
            unsigned p=pixels[y*size+x];
            raw.push_back((p>>11)*255/31);
            raw.push_back(((p>>5)&63)*255/63);
            raw.push_back((p&31)*255/31);
        }
    }
    uLongf n=compressBound(raw.size());
    Bytes zipped(n);
    int result=compress2(zipped.data(),&n,raw.data(),raw.size(),9);
    assert(result==Z_OK);
    zipped.resize(n);
    chunk(out,"IDAT",zipped);
    chunk(out,"IEND",{});
    assert(out);
}

int main(int argc,char**) {
    setenv("TZ","PST8PDT,M3.2.0,M11.1.0",1);
    tzset();
    WallClock wall;
    tm local{};
    bool dated;
    char date[32]={};
    assert(wall.read(0,0,local,dated)==-1 && !dated);
    assert(wall.set("23:59:59",100000));
    assert(wall.read(0,100001,local,dated)==0 && !dated);
    assert(!wall.set("23:59:59 2026-02-29",0));
    assert(!wall.set("23:59:59 garbage",0));
    assert(!wall.set("23:59:59 2026-12",0));
    assert(!wall.set("02:30:00 2026-03-08",0)); // US Pacific spring gap
    char clockText[12];
    assert(std::string(WallClock::formatTime(clockText,0,true))=="AM");
    assert(std::string(clockText)=="12:00");
    assert(std::string(WallClock::formatTime(clockText,720,true))=="PM");
    assert(std::string(clockText)=="12:00");
    assert(!*WallClock::formatTime(clockText,-1,true) && std::string(clockText)=="--:--");
    assert(!Battery::decode(-1,-1,-1).known);
    assert(!Battery::decode(0x20,0,85).present);
    assert(Battery::decode(8,0x40,255).percent==-1);
    assert(Battery::decode(8,0x40,0).percent==0);
    assert(Battery::decode(8,0x20,100).charging);
    assert(wall.set("23:59:59 2028-02-28",123));
    assert(wall.read(0,124,local,dated)==0 && dated);
    WallClock::formatDate(date,local);
    assert(std::string(date)=="Tuesday, Feb 29");
    assert(wall.set("23:59:59 2026-12-31",0));
    assert(wall.read(0,1,local,dated)==0 && dated);
    WallClock::formatDate(date,local);
    assert(std::string(date)=="Friday, Jan 1");
    // Midnight UTC is still the previous afternoon in California.
    assert(wall.read(1704067200,1,local,dated)==16*60 && dated);
    WallClock::formatDate(date,local);
    assert(std::string(date)=="Sunday, Dec 31");
    assert(wall.set("07:42:00 2026-12-13",0));
    assert(wall.read(0,0,local,dated)==462 && dated);
    WallClock::formatDate(date,local);
    assert(std::string(date)=="Sunday, Dec 13");
    WallClock::formatDate(date,local,true);
    assert(std::string(date)=="Sunday, 13 Dec");
    WallClock::formatDate(date,local);
    std::ifstream f("firmware/font.bin",std::ios::binary);
    Bytes atlas(std::istreambuf_iterator<char>(f),{});
    assert(atlas.size()>6*128*4);
    std::vector<uint16_t> pixels(size*size);
    Canvas c{pixels.data(),atlas.data()};
    assert(hit(0,0,true)==None && hit(233,233,true)==Inspect);
    assert(hit(-32768,-32768,false)==None && hit(466,233,true)==None);
    assert(hit(115,110,false)==ChangeFinish);
    for (int x : {180,mid,285}) assert(hit(x,110,false)==ShowClock);
    assert(hit(233,250,false)==TapTimer && hit(300,385,false)==ToggleUnits);
    View v{"07:42","Standby",true,false,0,462,93.1f,126.4f,0,false,false,false,false,false,date};
    auto check=[&](const std::string &name) {
        auto background=pixels[0];
        for (int y=0;y<size;++y)
            for (int x=0;x<size;++x)
                if (pixels[y*size+x]!=background)
                    assert((x-mid)*(x-mid)+(y-mid)*(y-mid)<230*230);
        if (argc>1 && name!="") png(name,pixels.data());
    };
    auto sample=[&](const std::string &name) {
        c.render(v);
        check(name);
        if (!v.clock) {
            // Active frames depend on elapsed shot time, never wall time or battery.
            auto original=pixels;
            auto changed=v;
            changed.time="23:59";
            changed.period="PM";
            changed.battery={};
            c.render(changed);
            assert(pixels==original);
        }
    };
    sample("");
    v.battery=Battery::decode(8,0x40,86);
    sample("standby");
    Options options;
    options.finish=2;
    options.configured=options.online=options.wifi=true;
    for (options.page=1;options.page<=3;++options.page) {
        c.menu(options,"Bluetooth",v.battery);
        check("settings"+std::to_string(options.page));
    }
    options.page=3;
    c.menu(options,"Subscribe failed",{});
    check("");
    v.clock=false;
    sample("ready");
    v.automatic=true;
    v.ms=28400;
    for (v.finish=0;v.finish<6;v.finish++) sample("brew"+std::to_string(v.finish));
    v.finish=0;
    v.automatic=false;
    v.lastShot=true;
    v.ms=30100;
    sample("result");
    v.fahrenheit=true;
    sample("");
    v.coffee=NAN;
    v.steam=NAN;
    v.manualResult=true;
    for (auto t : {0u,59900u,100100u,3599999u,UINT32_MAX}) {
        v.ms=t;
        sample("");
    }
    v.cleaning=true;
    sample("");
    v.clock=true;
    v.status="Subscribe failed";
    v.date="Wednesday, Sep 30";
    v.period="PM";
    v.battery=Battery::decode(8,0x20,100);
    for (v.minute=0;v.minute<25;++v.minute) sample("");
    v.battery={}; v.period=""; v.date="";
    v.time="--:--";
    for (v.minute=0;v.minute<25;++v.minute) sample("");
}
