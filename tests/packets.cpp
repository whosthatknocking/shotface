#include "../firmware/src/packet.h"
#include <cassert>

int main() {
    Dashboard panel;
    auto emit = [&](const char* raw, uint32_t now) {
        JsonDocument json;
        auto err = deserializeJson(json, raw);
        assert(!err);
        panel.accept(json, now);
    };
    emit(R"({"MachineMode":"BrewingMode"})", 10);
    assert(!panel.standby);
    emit(R"({"BrewingStartedGroup1DoseIndex":"0"})", 100);
    emit(R"({"CoffeeBoiler1UpdateTemperature":"93.5"})", 200);
    assert(panel.timer.automatic && panel.coffee==93.5f && panel.timer.value(350)==250);
    emit(R"({"BrewingUpdateGroup1Time":7.8,"BrewingUpdateGroup1Ev":true})", 8000);
    assert(panel.timer.value(8100)==8000);
    emit(R"({"BrewingStoppedGroup1Time":27.9})", 28100);
    assert(panel.timer.lastShot==27900 && !panel.timer.automatic);
    emit(R"({"BrewingStartedGroup1DoseIndex":"0"})", 29000);
    emit(R"({"FlushStoppedGroup1Time":2.1})", 31100);
    assert(panel.timer.lastShot==27900 && !panel.timer.automatic);
    emit(R"({"BrewingUpdateGroup1Backflush":"true"})",32000);
    assert(panel.timer.cleaning);
    emit(R"({"BrewingUpdateGroup1Ev":false})",33000);
    assert(!panel.timer.cleaning);
    emit(R"({"MachineMode":"StandBy"})",34000);
    assert(panel.standby && std::isnan(panel.coffee));
}
