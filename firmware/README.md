# M5Stack Core2 setup

Use an original ESP32 **Core2** with a USB-C data cable. The 320 × 240 build targets PlatformIO’s m5stack-core2 definition. CoreS3, Core Basic and Waveshare boards need different firmware. No computer is required after setup. This native prototype uses the machine’s BLE shot notifications directly.

## Build and load

From the project root on a computer with Python 3.11, create an isolated build environment. The first build downloads the toolchain and libraries. Use the same shell for the following commands.

```sh
python3.11 -m venv .venv-esp
source .venv-esp/bin/activate
export PLATFORMIO_CORE_DIR="$PWD/.local/platformio"
python -m pip install platformio pyserial intelhex setuptools
pio run -d firmware
pio device list
```

Choose the Core2 port shown by the list. Replace the example below. Uploading replaces the program on that board. Close serial monitors first.

```sh
PORT=/dev/cu.usbserial-EXAMPLE
pio run -d firmware -t upload --upload-port "$PORT"
python firmware/setup_usb.py "$PORT" --pair
```

The helper sets the RTC to the computer’s local wall time. It then asks the board to scan, prints matching devices, and prompts you to choose your machine. Follow [La Marzocco’s Bluetooth setup for Linea Micra](https://www.lamarzocco.com/it/en/app/support/bluetooth-connection-setup/) to enter pairing mode when prompted. Avoid other active Bluetooth clients. The board reads pairing information in pairing mode, authenticates and subscribes. No credentials are entered in source code. The helper expects a previously unpaired board.

A **Bluetooth** status confirms subscription. Confirm a real extraction and standby before trusting the display. If clock time drifts or daylight saving time changes, run the helper without `--pair`. No network time synchronization is enabled.

## Controls

- Tap the clock to see the timer. Tap the upper-right time to return to the clock. The next automatic extraction opens the timer.
- Tap the center to start or stop a manual timer. A machine event takes precedence. The last confirmed shot stays in memory until reset. A manual result is labeled separately.
- Tap either temperature to switch °C/°F. Dashes mean the machine has not supplied a value. Tap the **shotface** title to cycle six header finishes. The board remembers this choice.
- The dial sweeps from 0 to 60 seconds. The number continues. The last completed duration comes from the machine’s stop message.
- A cold start may show the clock until a mode update arrives. Physical power loss and radio loss both cause disconnection. A manual timer remains available.

## Diagnose

At 115200 baud with newline termination, the commands are `scan` when disconnected, `pair AA:BB:CC:DD:EE:FF` using your own selected device, `time HH:MM:SS`, and `forget`. The last removes Shotface’s stored machine pairing and restarts the board. Settings reside in NVS without flash encryption. Clear them before transferring the board. Do not share memory dumps.

If pairing is rejected, confirm pairing mode, close other BLE clients and retry. After three connected failures, restart the board or repeat explicit pairing. If the device shows **No shot counter**, check firmware compatibility using the [computer test](../docs/pi.md). The timer still works by touch. Do not run both readers together.

## Implementation

A FreeRTOS worker handles the selected device, connection, authentication, subscription and periodic read of machine mode. Incoming data crosses a bounded queue to the UI. The first subscription packet is discarded because the gateway may replay its last event. The shot clock runs from the MCU millisecond counter. A late packet can advance the display. An eight-second gap in brew events cancels an unconfirmed result. Telemetry availability, packet cadence and field formats need real-machine verification.

The field names and BLE behavior follow [pylamarzocco 2.6.0](https://pypi.org/project/pylamarzocco/2.6.0/). Its [MIT notice](PYLAMARZOCCO-LICENSE.txt) is included. Shotface does not embed the Strumento firmware.
