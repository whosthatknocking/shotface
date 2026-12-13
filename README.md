# Shotface

A standalone touchscreen shot timer and standby clock for a La Marzocco Linea Micra. The primary build runs on the **Waveshare ESP32-S3-Touch-AMOLED-1.75C** in its aluminum case. It listens directly over Bluetooth Low Energy (BLE). No permanent computer, Home Assistant, machine account or internal wiring is required. Shotface has no machine controls.

**[Open the interactive gallery](https://whosthatknocking.github.io/shotface/web/round.html)** · [View all screens on GitHub](docs/gallery.md)

[![Machine on, a 28.4-second extraction in red and the standby clock with date](docs/shotface-175c.png)](https://whosthatknocking.github.io/shotface/web/round.html)

Try six face colors, inspect the settings pages and see the last-shot screen. To use the gallery offline, open `web/round.html` in a browser. The gallery starts with a red brewing example. The device starts with a white face and remembers your choice. The example uses sample data and the same 466 × 466 pixel renderer as the firmware. The silver bezel is illustrative. Display brightness, reflections and physical scale will differ.

## Build the round display

1. Check the [parts and enclosure](hardware/README.md). Use a separate USB power source to keep the clock lit when the Micra is off.
2. Follow the [build, USB setup and pairing guide](firmware/README.md). The clock can use a USB time setting or optional Wi-Fi time sync. Automatic timing uses Bluetooth events. Both automatic and manual timing use the ESP32 monotonic clock.
3. Run the [bench checks](docs/validation.md). **Prototype** · Physical pairing, event timing, radio range, screen alignment, touch orientation and long-term clock behavior still need a real 1.75C and Micra.

The dial shows elapsed seconds, the last confirmed shot and coffee and steam temperatures when reported. A manual timer is available without a machine. Standby opens a dim clock. A lost link shows connection status because it cannot establish the machine's power state.

If you already have a computer nearby, try the [Mac or Linux Bluetooth check](docs/pi.md#check-the-micra-first). Confirm that a real extraction starts and stops the dial. Close the computer reader before connecting the display. The machine may allow only one persistent client.

## Quick controls

**PWR** blanks or wakes the screen. Double-press to change brightness. **BOOT** switches views. Double-press to start or stop the manual timer, or hold to open [settings](firmware/README.md#side-buttons-and-settings). Live shots take priority and wake a blanked display. The standby clock shows a battery icon when the controller detects a cell. The example shows 86% charge.

## Other builds

- **M5Stack Core2** · [320 × 240 firmware](firmware/README.md#core2-alternative) and [Core2-only cradle](hardware/core2-cradle.stl).
- **Raspberry Pi or Mac** · [Setup](docs/pi.md) and [interactive rectangular demo](web/index.html). The Python reader also supports setpoint, water status and five confirmed shots where available. Open the local HTML file and tap the dial to start and stop a simulated shot.

[Changes for the 1.75C](docs/175c.md) · [Research and validation](docs/validation.md)

This independent project is unaffiliated with La Marzocco, Waveshare, M5Stack and Strumento. Git history stays local. Pairings, personal settings and build caches are excluded.

## License

Shotface is released under the [MIT License](LICENSE).

The Barlow font and its generated glyph atlas remain under the [SIL Open Font License 1.1](firmware/Barlow-OFL.txt). The [pylamarzocco MIT notice](firmware/PYLAMARZOCCO-LICENSE.txt) is included separately.
