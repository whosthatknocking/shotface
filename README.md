# Shotface

A standalone touchscreen shot timer and standby clock for a La Marzocco Linea Micra. Both builds listen over Bluetooth Low Energy (BLE). They do not operate the machine. No permanent computer, Home Assistant, cloud account or internal wiring is required.

**Prototype status** · The Core2 firmware compiles and both software paths have tests using synthetic events. Physical pairing, event timing, touchscreen behavior, Bluetooth range and cradle fit still need validation. Test your Micra before ordering parts if possible.

[Try the interactive demo](web/index.html) by opening the local file in a browser. Tap the dial once to start, again to stop. Tap the time to show the clock. Tap **shotface** to cycle [header colors](docs/blue.png). The mock readings stay in the browser. GitHub displays the source, so open the local copy.

![Shotface demo showing 28.4 seconds and sample boiler temperatures](docs/panel-800.png)

## Choose a build

| | ESP32 · recommended for size | Raspberry Pi · recommended for visibility |
|---|---|---|
| Hardware | M5Stack Core2, 2-inch touch, built-in case | Pi 4B + Waveshare 4.3-inch DSI LCD with case |
| Automatic timer | Native C++ BLE implementation, experimental | Python with pylamarzocco 2.6.0 |
| Machine data | Coffee and steam temperatures when reported, last shot | Also brew setpoint, water status and last five confirmed shots |
| Standby | Dimmed local RTC clock, set via USB | Clock and date from the operating system |
| Start here | [Core2 setup](firmware/README.md) · [printable stand](hardware/core2-cradle.stl) | [Mac compatibility check and Pi setup](docs/pi.md) |

**First decision** · Run the [Bluetooth check](docs/pi.md#check-the-micra-first) on a nearby Mac or Linux computer. A successful subscription only establishes support. Confirm that an actual extraction starts and stops the dial. Stop the computer reader before connecting the Core2. The machine may allow only one persistent Bluetooth client.

[Parts, enclosure and design notes](hardware/README.md) · [Bench checklist and software tests](docs/validation.md) · [Clock preview](docs/clock.png)

Standby is a reported machine state. With mains power cut or the Bluetooth link lost, the clock shows a connection message instead. A dropped link is not proof that the machine is off. A separate power supply keeps the display running.

The project is independent of La Marzocco, M5Stack and Strumento. Git history is local. Pairings, build caches and personal settings stay outside version control.
