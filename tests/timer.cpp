#include "../firmware/src/timer.h"
#include <cassert>

int main() {
    Timer t;
    t.brew(100, 13000, false); // reconnect after boot, before 13s of uptime
    assert(t.value(200) == 13100);
    t.brew(300, 13100, false);
    t.tap(350);
    assert(t.value(400) == 13300);
    t.stop(27700);
    t.brew(500, 0, true);
    t.stop(0); // flush
    assert(t.value(600) == 27700);
    t.backflush(600);
    t.stop(14000);
    assert(t.lastShot == 27700);
    t.tap(UINT32_MAX - 200);
    t.tap(299);
    assert(t.value(500) == 500 && t.lastShot == 27700);
    t.brew(1100, 0, true);
    t.expire(9200);
    assert(!t.automatic && t.value(9200) == 27700);
}
