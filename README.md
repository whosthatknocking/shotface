# Shotface

A standalone touchscreen shot timer and standby clock for a La Marzocco Linea Micra. The primary build runs on the **Waveshare ESP32-S3-Touch-AMOLED-1.75C** in its aluminum case. It listens directly over Bluetooth Low Energy (BLE). No permanent computer, Home Assistant or internal wiring is required. Shotface has no machine controls.

**[Open the interactive gallery](https://whosthatknocking.github.io/shotface/web/round.html)** · [View all screens on GitHub](docs/gallery.md)

[![Machine on, a 28.4-second extraction in red and the standby clock with date](docs/shotface-175c.png)](https://whosthatknocking.github.io/shotface/web/round.html)

Choose a swatch to change the brewing example. Expand **Side buttons and settings** for the three menu previews. For offline viewing, open `web/round.html` in a local copy of the repository.

The gallery starts in red. The device starts in white and remembers your choice. The firmware renderer draws the 466 × 466 screens with sample readings. The bezel is illustrative.

## Build the round display

1. Check the [parts and enclosure](hardware/README.md). Use a separate USB power source to keep the clock lit when the Micra is off.
2. Follow the [build, USB setup and pairing guide](firmware/README.md). The clock can use a USB time setting or optional Wi-Fi time sync. Automatic timing uses Bluetooth events. Both automatic and manual timing use the ESP32 monotonic clock.
3. Run the [bench checks](docs/validation.md). **Prototype** · Physical pairing, event timing, radio range, screen alignment, touch orientation and long-term clock behavior still need a real 1.75C and Micra.

The active dial shows the timer and reported boiler temperatures. After an extraction, it shows the last confirmed duration. Manual timing works without a machine. The time of day, date and battery gauge appear on the standby clock when available. A lost link shows connection status because it cannot establish the machine's power state.

**Before buying hardware**, try the [Mac or Linux Bluetooth check](docs/pi.md#check-the-micra-first). The [tested Micra](docs/pairing.md#bluetooth-test-results) returned an empty key during direct pairing. The ESP32 currently depends on that method. Account setup works on a computer only. Close the computer reader before connecting the display because the Micra may allow only one persistent client.

On the Mac, [account setup](docs/pi.md#optional-account-setup) succeeded after the owner paired the machine again in the official app. We verified standby, wake, live boiler readings and automatic timer start and reset during a [short run](docs/validation.md#live-timer-check-on-the-mac). Saving a full extraction and testing the physical 1.75C remain open.

## Quick controls

- **Touch** the standby screen to open the dial. Tap the mode label above the digits to return when idle. Tap the digits for manual timing, the temperatures for units or the 20-second mark for colors.
- **PWR** blanks or wakes the idle screen. Double-press to change brightness.
- **BOOT** switches views. Double-press for manual timing or hold to open [settings](firmware/README.md#side-buttons-and-settings).

A new shot wakes a blanked display and takes priority over manual controls.

## Other builds

- **M5Stack Core2** · [320 × 240 firmware](firmware/README.md#core2-alternative) and [Core2-only cradle](hardware/core2-cradle.stl).
- **Raspberry Pi or Mac** · [Setup](docs/pi.md) and [rectangular preview](docs/panel-800.png). Tap Coffee to change units, Steam to see the brew target or Shots to review up to five confirmed extractions from the current server session. See [dashboard controls and diagnostics](docs/pi.md#live-dashboard) for details. Open `web/index.html` locally and tap the dial to start and stop a simulated shot.

[Changes for the 1.75C](docs/175c.md) · [Research and validation](docs/validation.md)

This independent project is unaffiliated with La Marzocco, Waveshare, M5Stack and Strumento. The [GitHub repository](https://github.com/whosthatknocking/shotface) is public. Pairings, personal settings and local build caches stay out of version control.

## License

Shotface is released under the [MIT License](LICENSE).

The Barlow font and its generated glyph atlas remain under the [SIL Open Font License 1.1](firmware/Barlow-OFL.txt). The [pylamarzocco MIT notice](firmware/PYLAMARZOCCO-LICENSE.txt) is included separately.
