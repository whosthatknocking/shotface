# Shotface firmware

## Waveshare 1.75C

Use **ESP32-S3-Touch-AMOLED-1.75C** with its USB-C data port. Confirm the full suffix before flashing. Other 1.75-inch displays may have different controllers and GPIO assignments. See [board notes](../docs/175c.md) and the [offline sample screens](../web/round.html).

From the project root on a computer with Python 3.11, run these commands in one shell. The initial build downloads the tools and libraries. The prebuilt font atlas is included.

```sh
python3.11 -m venv .venv-esp
source .venv-esp/bin/activate
export PLATFORMIO_CORE_DIR="$PWD/.local/waveshare"
export UV_CACHE_DIR="$PWD/.local/uv"
python -m pip install platformio pyserial intelhex setuptools
pio run -d firmware -e waveshare175c
pio device list
```

Close any serial monitors and substitute the actual USB serial port. Uploading replaces the factory application. Check the [vendor guide](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.75C) if the USB port does not appear. Run the device list again if the port changes after upload.

```sh
PORT=/dev/cu.usbmodemEXAMPLE
pio run -d firmware -e waveshare175c -t upload --upload-port "$PORT"
python firmware/setup_usb.py "$PORT" --pair
```

The helper sets the computer's local time, scans on the board and prompts for your machine's advertised address. Follow [La Marzocco’s Bluetooth instructions](https://www.lamarzocco.com/it/en/app/support/bluetooth-connection-setup/) when prompted. Close other BLE readers first. Only use `--pair` on an unpaired display. The machine pairing persists after reboot.

**Bluetooth** confirms subscription. Check a normal extraction and standby before relying on the display. Pairing and field availability depend on the Micra firmware. The display will also work as a manual timer.

### Clock and power

The 1.75C shows the local weekday, month and day below the time in standby. The USB helper sends your computer's local date and time together. You can also send `time 07:42:00 2026-12-13` over serial. A time-only command leaves the date hidden until a dated setting or network sync arrives. A synchronized network clock takes priority.

Keep the display on its own USB power. By default Wi-Fi stays off. The clock shows `--:--` until set. For USB time alone, run the helper without `--pair` after each restart or time change. The 1.75C uses elapsed time from the ESP32 since synchronization. It does not assume a battery-backed clock. Moving the USB cable from a computer to a power supply may restart the board.

For automatic time after power loss, run the following once. Substitute a suitable POSIX time zone. The example uses US Pacific time with daylight saving. Enter the 2.4 GHz network name and password when prompted, then restart the display.

```sh
python firmware/setup_usb.py "$PORT" --wifi 'PST8PDT,M3.2.0,M11.1.0'
```

This enables network time through pool.ntp.org and time.google.com. Until the first successful sync, a fresh USB time setting is used if available. The BLE timer works independently of Wi-Fi and wall-clock changes. The helper confirms storage only. Check time on the screen after restart. To remove Wi-Fi settings run `python firmware/setup_usb.py "$PORT" --no-wifi` and restart.

### Round controls

- Tap the clock to open the dial. Tap the time at upper right to return. A machine wake or new shot opens the dial.
- Tap the center to start or stop the manual timer. Automatic brewing and backflush take precedence. Last shot and manual result are separate. Restarting clears both.
- Tap the temperatures to switch °C/°F. Dashes mean no reading. The red sweep stops at 60 seconds while the digits continue.
- Tap **SHOTFACE** at upper left to cycle white, blue, red, yellow, silver and charcoal. The board remembers the finish.
- The idle dial dims after 90 seconds. The standby clock uses low brightness, black pixels and a small position change each minute. For a dark screen after 15 minutes in clock view, send `sleep on` over serial and restart. The first tap wakes the clock. Send `sleep off` and restart to keep the clock visible. This blanks only the screen. The BLE worker remains active.

## Core2 alternative

Use the original ESP32 M5Stack Core2 with a separate PlatformIO directory. The Arduino 2.x and 3.x toolchains can replace each other's packages when installed together. Activate the same Python environment, then run

```sh
export PLATFORMIO_CORE_DIR="$PWD/.local/platformio"
pio run -d firmware -e core2
pio device list
PORT=/dev/cu.usbserial-EXAMPLE
pio run -d firmware -e core2 -t upload --upload-port "$PORT"
python firmware/setup_usb.py "$PORT" --pair
```

The 320 × 240 version uses the Core2 RTC, USB time setting and six header colors. Tap the title to change color, time to view the clock, center for manual timing and temperatures to switch units. Wi-Fi and clock blanking commands are specific to the 1.75C. Restore `PLATFORMIO_CORE_DIR="$PWD/.local/waveshare"` before switching back.

## Diagnose

Use a serial monitor at 115200 baud with newline termination. Commands include `scan` when disconnected, `pair AA:BB:CC:DD:EE:FF` with your selected device, `time HH:MM:SS` and `forget`. The last removes Shotface's machine pairing and restarts. Clear any Wi-Fi configuration separately. Settings are stored in NVS without flash encryption. Erase the board before transferring it. Keep credentials and memory dumps private.

If pairing is rejected, confirm pairing mode, close other BLE clients and retry. After three connected failures, restart the board or repeat explicit pairing. If the device shows **No shot counter**, check compatibility using the [computer test](../docs/pi.md). Do not run both readers together.

## Implementation

A FreeRTOS worker handles connection, authentication, subscription and periodic machine mode reads. Incoming data crosses a bounded queue to the UI. The first subscription packet is discarded because the gateway may replay its last event. A late packet can advance the timer. An eight-second gap in brew events cancels an unconfirmed result. Telemetry availability, packet cadence and field formats need real-machine verification.

The field names and BLE behavior follow [pylamarzocco 2.6.0](https://pypi.org/project/pylamarzocco/2.6.0/). Its [MIT notice](PYLAMARZOCCO-LICENSE.txt) is included. Shotface does not embed the Strumento firmware.
