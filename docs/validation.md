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
| Overnight | Check clock drift, brightness, wake timing and whether another app can still connect. |
| Physical fit | Check clearances, cable, feet, tap stability, radio reception and screen legibility at working distance. |

If subscription is unsupported, manual timing still works. Check official firmware availability before considering another transport. Neither build infers pressure, flow, dose or yield from elapsed time.

## Software checks

From the project root after installing the relevant dependencies, run

```sh
.venv/bin/python -m unittest discover -s tests
PLATFORMIO_CORE_DIR="$PWD/.local/platformio" pio run -d firmware -e core2
mkdir -p .local
c++ -std=c++17 tests/timer.cpp -o .local/timer && .local/timer
c++ -std=c++17 -I firmware/.pio/libdeps/core2/ArduinoJson/src tests/packets.cpp -o .local/packets && .local/packets
.venv/bin/python -m pip install playwright
.venv/bin/python -m playwright install chromium
.venv/bin/python tests/browser.py
```

For a uv environment use `uv pip install playwright` instead of the pip line. Add `--capture` to the browser test to refresh the screenshots. The optional CHROMIUM environment variable selects an installed browser executable.

Local results on December 12, 2026 include a successful Core2 build, two passing native C++ test programs, seven passing Python tests and a passing Chromium run at 800 × 480, 480 × 320 and 1280 × 720. Browser checks include touch targets via clicks, six header selections, clock, fake shot events, a real loopback stream without a machine and clean shutdown. The STL was reloaded as a closed volume. These checks used no physical Micra, ESP32, Pi, or printer.

## 1.75C checks · December 13, 2026

Local builds succeeded for waveshare175c and core2 with separate tool directories. The first 1.75C build exposed a change in the Arduino SPI API. GFX 1.7.0 supports the API used by Arduino-ESP32 3.3.9. The final link map includes the qio_opi libraries and the embedded font in flash. No physical display was flashed.

The native dial test checks touch regions and every drawn pixel against a circular safe area. Samples cover six finishes, a long duration, unknown values, Fahrenheit, cleaning, standby drift and a lost connection. The gallery was checked at desktop and phone widths. The USB test uses a simulated serial port. The timer, event parser, seven Python tests and rectangular browser suite also passed.

After following [firmware setup](../firmware/README.md), run these additional checks at the project root. The desktop renderer needs a C++17 compiler and zlib. Both browser tests use Playwright.

```sh
PLATFORMIO_CORE_DIR="$PWD/.local/waveshare" pio run -d firmware -e waveshare175c
PLATFORMIO_CORE_DIR="$PWD/.local/platformio" pio run -d firmware -e core2
.venv-esp/bin/python tests/usb.py
c++ -std=c++17 -Wall -Wextra tests/dial.cpp -lz -o .local/dial
.local/dial --capture
.venv/bin/python tests/round_browser.py --capture
```

Omit both `--capture` flags for tests without rewriting the gallery images. To rebuild the checked-in font atlas from the project root, use the commands below, then repeat the renderer and firmware builds. The generator checks the source digest. The original build used FreeType 2.13.2.

```sh
curl -fLsS https://raw.githubusercontent.com/google/fonts/main/ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf -o .local/barlow.ttf
.venv-esp/bin/python -m pip install freetype-py==2.5.1
.venv-esp/bin/python tools/font.py
```

### Still requires hardware

1. Confirm a centered dial, correct red color, no tearing and touch alignment on all four control regions. Hold a finger on the center and check that one press causes one action.
2. Check the dimmer at 90 seconds, clock movement over a minute and optional blanking at 15 minutes. A tap should wake a blank screen. A brew must open the dial.
3. Cycle USB power. Verify the unset clock offline and time recovery on configured Wi-Fi. Confirm that loss of internet during an extraction has no effect on the shot timer.
4. Complete the Micra bench checklist above with and without Wi-Fi. Check Bluetooth reconnection, backflush behavior and temperature reporting. No physical timing accuracy or service life has been established.
