# Shotface firmware

## Waveshare 1.75C

Use **ESP32-S3-Touch-AMOLED-1.75C** with its USB-C data port. Confirm the full suffix before flashing. Other 1.75-inch displays may have different controllers and GPIO assignments. See [board notes](../docs/175c.md) and the [sample screens](../docs/gallery.md).

From the project root on a computer with Python 3.11, run these commands in one shell. The initial build downloads the tools and libraries. The prebuilt font atlas is included.

```sh
python3.11 -m venv .venv-esp
source .venv-esp/bin/activate
export PLATFORMIO_CORE_DIR="$PWD/.local/waveshare"
export UV_CACHE_DIR="$PWD/.local/uv"
python -m pip install --cache-dir "$PWD/.local/pip" platformio pyserial intelhex setuptools
firmware/build.sh waveshare175c
pio device list
```

The wrapper keeps packages and outputs in the project. A successful Waveshare build produces `.local/waveshare/build/waveshare175c/firmware.factory.bin` and its application image. The Core2 build uses `.local/platformio/build/core2/`. Use the matching upload command below.

Close any serial monitors and substitute the actual USB serial port. Uploading replaces the factory application. Check the [vendor guide](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.75C) if the USB port does not appear. Run the device list again if the port changes after upload.

```sh
PORT=/dev/cu.usbmodemEXAMPLE
firmware/build.sh waveshare175c -t upload --upload-port "$PORT"
python firmware/setup_usb.py "$PORT" --pair
```

The helper copies the computer's local date and time to the board, scans on the board and prompts for your machine's advertised address. Follow [La Marzocco’s Bluetooth instructions](https://www.lamarzocco.com/it/en/app/support/bluetooth-connection-setup/) when prompted. Close other BLE readers first. Only use `--pair` on an unpaired display. The machine pairing persists after reboot.

The USB helper prints **Bluetooth** on subscription. The Device page reports **Connected**. Check a normal extraction and standby before relying on the display. Pairing and field availability depend on the Micra firmware. If the machine returns no pairing key, [optional account setup](../docs/pi.md#optional-account-setup) can test Bluetooth on a computer. The board currently requires direct pairing. The display will also work as a manual timer.

### Clock and power

The 1.75C shows the local weekday, month and day below the time in standby. The USB helper sends your computer's local date and time together. You can also send `time 07:42:00 2026-12-13` over serial. A time-only command leaves the date hidden until a dated setting or network sync arrives. A synchronized network clock takes priority.

Keep the display on its own USB power. By default Wi-Fi stays off. The clock shows `--:--` until set. For USB time alone, run the helper without `--pair` after each restart or time change. The 1.75C uses elapsed time from the ESP32 since synchronization. It does not assume a battery-backed clock. Moving the USB cable from a computer to a power supply may restart the board.

For automatic time after power loss, run the following once. Substitute a suitable POSIX time zone. The example uses US Pacific time with daylight saving. Enter the 2.4 GHz network name and password when prompted, then restart the display.

```sh
python firmware/setup_usb.py "$PORT" --wifi 'PST8PDT,M3.2.0,M11.1.0'
```

This enables network time through pool.ntp.org and time.google.com. Until the first successful sync, a fresh USB time setting is used if available. The BLE timer works independently of Wi-Fi and wall-clock changes. The helper confirms storage only. Check time on the screen after restart. To remove Wi-Fi settings run `python firmware/setup_usb.py "$PORT" --no-wifi` and restart.

### Side buttons and settings

These gestures apply after startup on the 1.75C. Leave BOOT released during a normal power-up. A hold during reset can select the board's download mode.

| Button | Press once | Double-press | Hold |
|---|---|---|---|
| PWR | Blank or wake the display | Cycle low, medium and high brightness | Native hardware power function |
| BOOT | Switch between dial and clock, or exit settings | Start or stop the manual timer | Open or close settings |

Allow about a third of a second for a single press. For a double press, press again within 320 ms of releasing the first press. Hold BOOT for at least 0.8 seconds. A single press or a screen tap on a blank display wakes it. Screen blanking keeps Bluetooth active. A hardware shutdown stops the program. An automatic shot or backflush wakes the screen and closes settings. During timing, brightness remains adjustable and the software blocks blanking and view changes. A physical power hold remains under hardware control.

Tap an adjustable setting to cycle its values. The Bluetooth and battery rows are read-only. **Next** cycles pages. **Done** returns to the previous view. Settings close after a minute of inactivity. Changes persist across restarts.

| Page | Available settings |
|---|---|
| [Display](../web/faces/settings1.png) | Face, brightness, temperature units and optional night dimming from 22:00 to 07:00 local time. Night dimming applies to idle views with a known time. |
| [Clock](../web/faces/settings2.png) | 12 or 24 hours, month or day first, automatic blanking after 15 minutes in clock view, and a shortcut to Device. |
| [Device](../web/faces/settings3.png) | Bluetooth status, Wi-Fi status and battery estimate. Tap Wi-Fi to enable or disable a saved network. Use the USB helper above to enter or remove credentials. |

When the board detects a battery, the standby clock and Device page show its remaining percentage. A plus sign means charging. A missing percentage appears as `--%`. The Device page reports a missing cell or unavailable controller. Allow 30 seconds for changes to appear. Both [battery options](../hardware/README.md) share the same build.

### Round controls

- Tap the clock to open the dial. Tap the mode label above the digits to return when idle. The dial shows elapsed seconds and boiler readings. Time of day, date and battery stay off the active dial. A machine wake or new shot opens the dial.
- Tap the center to start or stop the manual timer. Automatic brewing and backflush take precedence. Last shot and manual result are separate. Restarting clears both.
- Tap the temperatures to switch °C/°F. Dashes mean no reading. The sweep stops at 60 seconds while the digits continue. It is white on the red face and red on the other finishes.
- Tap the upper-left scale near the 20-second mark to cycle white, blue, red, yellow, silver and charcoal. The board remembers the finish.
- The idle dial dims after 90 seconds. The standby clock uses low brightness, black pixels and a small position change each minute. To enable 15-minute blanking, use the Clock page or send `sleep on` over serial and restart. The first tap wakes the clock. Send `sleep off` and restart to keep the clock visible. This blanks only the screen. The BLE worker remains active.

## Core2 alternative

Use the original ESP32 M5Stack Core2 with a separate PlatformIO directory. The Arduino 2.x and 3.x toolchains can replace each other's packages when installed together. Activate the same Python environment, then run

```sh
export PLATFORMIO_CORE_DIR="$PWD/.local/platformio"
firmware/build.sh core2
pio device list
PORT=/dev/cu.usbserial-EXAMPLE
firmware/build.sh core2 -t upload --upload-port "$PORT"
python firmware/setup_usb.py "$PORT" --pair
```

The 320 × 240 version uses the Core2 RTC, USB time setting and six header colors. Tap the left half of the header to change color, the right half to view the clock, the center for manual timing and the temperatures to switch units. Wi-Fi and clock blanking commands are specific to the 1.75C. Restore `PLATFORMIO_CORE_DIR="$PWD/.local/waveshare"` before switching back.

## Diagnose

Use a serial monitor at 115200 baud with newline termination. On an unpaired display, use `scan` and `pair AA:BB:CC:DD:EE:FF` with your selected device. Use `time HH:MM:SS` to set the time or `forget` to remove the machine pairing and restart. Clear any Wi-Fi configuration separately. Settings are stored in NVS without flash encryption. Erase the board before transferring it. Keep credentials and memory dumps private.

If pairing is rejected, confirm pairing mode, close other BLE clients and retry. After three connected failures, restart the board. To replace a saved pairing, send `forget` first and wait for the board to restart. A **Discovery failed** message means the board connected but could not list services. **Save failed** means the pairing could not be stored. If the device shows **No shot counter**, check compatibility using the [computer test](../docs/pi.md). Do not run both readers together.

## Implementation

A FreeRTOS worker explicitly discovers services on every new BLE connection before any characteristic lookup. It handles connection, authentication, subscription and periodic machine mode reads. Incoming data crosses a bounded queue to the UI. The first subscription packet is discarded because the gateway may replay its last event. Separate elapsed-time and valve-open packets can establish a late start within eight seconds of each other. A time value alone cannot start an idle timer. A late packet can advance the timer. An eight-second gap in brew events cancels an unconfirmed result. Telemetry availability, packet cadence and field formats need real-machine verification.

The field names and BLE behavior follow [pylamarzocco 2.6.0](https://pypi.org/project/pylamarzocco/2.6.0/). Its [MIT notice](PYLAMARZOCCO-LICENSE.txt) is included. Shotface does not embed the Strumento firmware.
