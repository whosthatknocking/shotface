# Research and verification

## Why choose local Bluetooth?

[La Marzocco’s local mode announcement](https://home.lamarzoccousa.com/local-mode-smart-scheduling/) confirms BLE capability on the Micra. [Home Assistant’s integration](https://www.home-assistant.io/integrations/lamarzocco/) keeps a Bluetooth connection active for timely brewing events. Neither guarantees the notification stream on every firmware version.

The unofficial [pylamarzocco client](https://github.com/zweckj/pylamarzocco#bluetooth-shot-counter) documents the newer firmware’s shot counter, subscription replay, partial telemetry, possible single-client limit and cloud timing delay. Both Shotface implementations use BLE events, with local interpolation. The 30-second status refresh is independent of shot timing. Tenths of a second are display resolution. Timing accuracy is unmeasured.

[Strumento](https://github.com/felixrieseberg/strumento) is an MIT-licensed Core2 alternative with a [browser installer](https://felixrieseberg.github.io/strumento/), analog temperature dial and settings controls. It uses Wi-Fi and a La Marzocco account. Its author reports testing the Linea Mini and expects Micra compatibility. Shotface focuses on display-only use, direct local timing and a clock in standby. The Core2 hardware leaves both software options open. Installing a different firmware replaces the current application.

## Bench checklist

These checks remain open. Use a normal coffee routine. Record observed results without serial numbers, addresses, credentials or raw packets.

| Check | Expected observation |
|---|---|
| Pair and subscribe | The intended device connects. A historical event does not start a new timer. |
| Standby and wake | Clock appears in standby. Timer panel opens on wake. Compare reported temperatures with the app where available. |
| Three shots | Record paddle and screen together on video. Compare start, stop and displayed results. Log timing error and pre-brew behavior for each shot. |
| Short flush | A provisional timer may start. A flush must not replace the last confirmed shot. |
| Disconnect during timing | No invented duration. Clock indicates a lost link. Recovery works and a manual timer is accessible. |
| Overnight | Check RTC drift, brightness, wake timing and whether another app can still connect. |
| Physical fit | Check clearances, cable, feet, tap stability, radio reception and screen legibility at working distance. |

If subscription is unsupported, manual timing still works. Check official firmware availability before considering another transport. Neither build infers pressure, flow, dose or yield from elapsed time.

## Software checks

From the project root after installing the relevant dependencies, run

```sh
.venv/bin/python -m unittest discover -s tests
pio run -d firmware
mkdir -p .local
c++ -std=c++17 tests/timer.cpp -o .local/timer && .local/timer
c++ -std=c++17 -I firmware/.pio/libdeps/core2/ArduinoJson/src tests/packets.cpp -o .local/packets && .local/packets
.venv/bin/python -m pip install playwright
.venv/bin/python -m playwright install chromium
.venv/bin/python tests/browser.py
```

For a uv environment use `uv pip install playwright` instead of the pip line. Add `--capture` to the browser test to refresh the screenshots. The optional CHROMIUM environment variable selects an installed browser executable.

Local results on December 12, 2026 include a successful Core2 build, two passing native C++ test programs, seven passing Python tests and a passing Chromium run at 800 × 480, 480 × 320 and 1280 × 720. Browser checks include touch targets via clicks, six header selections, clock, fake shot events, a real loopback stream without a machine and clean shutdown. The STL was reloaded as a closed volume. These checks used no physical Micra, ESP32, Pi, or printer.
