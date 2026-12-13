# Hardware and industrial design

USD listings checked December 12, 2026. Confirm the revision, local availability, shipping and taxes before buying. Nothing has been ordered.

## Selected display · Waveshare 1.75C

Choose the [ESP32-S3-Touch-AMOLED-1.75C](https://www.waveshare.com/esp32-s3-touch-amoled-1.75c.htm). Waveshare lists **33692** without battery and **33691** with battery in its [hardware guide](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-1.75C). Check the SKU on the package. Both use the same firmware. The 33691 build can show the battery percentage and charging state. Plan for a USB-C data cable and an independent USB supply for continuous use with either version. The display, capacitive touch, BLE radio and aluminum enclosure are integrated. No separate ESP32 or printed back is needed.

The round 466 × 466 screen works well as a compact instrument. It leaves less space for secondary readings than the Pi setup. The layout prioritizes elapsed time, coffee and steam. [Compare all six face colors](https://whosthatknocking.github.io/shotface/web/round.html) and [check the pin map](../docs/175c.md).

Start with a small padded desk stand. If printing a pedestal, try a 15–20° rear tilt with a low front lip, a cable exit that clears the USB plug, side access for both buttons and a broad nonslip foot. Measure the case and cable before modeling the retaining surfaces. Keep the display clear of the splash path. The STL below fits only the Core2 design.

## Earlier alternatives

| Build | Parts and observed price | Tradeoffs |
|---|---|---|
| **Core2** | [M5Stack Core2 v1.3, K010-V13](https://shop.m5stack.com/products/m5stack-core2-esp32-iot-development-kit-v1-3) $42.90, or [v1.1, K010-V11](https://shop.m5stack.com/products/m5stack-core2-esp32-iot-development-kit-v1-1) $46.90. Add a USB-C data cable and a separate regulated USB supply per board specification. | 54 × 54 × 16.5 mm with a 2-inch 320 × 240 capacitive display, Bluetooth, clock and case. The firmware targets the Core2 family. Verify revision-specific power, touch and RTC behavior. The v1.1 also has a documented Strumento option. |
| **Most readable** | [Pi 4B 2 GB](https://www.raspberrypi.com/news/price-increases-for-2gb-raspberry-pi-4-and-raspberry-pi-5/) $67.50 reference, [Waveshare 18645](https://www.waveshare.com/4.3inch-dsi-lcd-with-case.htm) $39.99 with case. Add official Pi 4 USB-C 15 W supply and 32 GB microSD. | Budget roughly $130–150 complete. 800 × 480 capacitive, landscape. Easier to inspect data and change the UI. Larger and slower to boot. The [bare 16239 panel](https://www.waveshare.com/4.3inch-dsi-lcd.htm) saves about $4. Choose the case kit unless printing your own enclosure. |
| **Metal case** | [DFRobot FIT0820](https://www.dfrobot.com/product-2326.html) $29.90 plus Pi 4B, supply and card | 3.5-inch SPI with 480 × 320 touch. Metal composition unspecified. Confirm display and touch drivers for the selected OS before purchase. [View the layout](../docs/panel-480.png). |
| **Larger ESP32 candidate** | [Waveshare ESP32-S3-Touch-LCD-3.5](https://www.waveshare.com/product/esp32-s3-touch-lcd-3.5.htm) $25.99–32.99 depending on package | 320 × 480 capacitive, Wi-Fi, BLE and RTC. Attractive if the 2-inch screen is too small. Requires a display, touch, power and clock port using the [board documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5). Do not flash the Core2 build. |

The [Waveshare aluminum PI4-CASE-LCD-3.5](https://www.waveshare.com/pi4-case-lcd-3.5.htm) is discontinued. It fits their 3.5-inch A/B/C modules. Only consider confirmed old stock with a matching display. No verified drop-in aluminum enclosure for the Core2 or the 4.3-inch kit was found. For a metal finish, an open aluminum desk stand with soft pads can support the stock enclosure. Check Bluetooth reception with the stand in place.

## How the design was chosen

The [Micra product photos](https://lamarzoccousa.com/home-products/espresso-machines/linea-micra/) pair a black paddle panel with bright trim, small gauge faces and red accents. The [Strumento gallery](https://felixrieseberg.github.io/strumento/) shows the legibility of a circular sweep and cream lettering. Shotface uses a 270° scale with a short perimeter hand that keeps the center clear for elapsed time. The outer scale measures seconds only. The hand is white on the red round face and red on the other finishes. No pressure or flow values are inferred.

The [US product page](https://lamarzoccousa.com/home-products/espresso-machines/linea-micra/) supplies the palette. Its rendered page background is #FFFFFF, heading text #212529 and primary button #D0223C. The active face uses those values directly. The 1.75C clock uses white on black. The dial uses Barlow Semi Condensed. Tap the upper-left scale on the round dial, the left half of the Core2 header or **linea micra** in the browser to cycle white, light blue, red, yellow, silver and charcoal. Blue #BAD8E4, yellow #F9DE58 and silver #C1C5C7 are visual approximations from the gallery. These are screen themes, not paint specifications or a claim of current finish availability. The ESP32 rounds colors to the display format. The browser adds a detailed lower strip. The Core2 dedicates that strip to the two boiler readings. The arc fills through 60 seconds. The number continues beyond one minute.

For the base, try matte black or warm ivory PETG first. [La Marzocco's finish guide](https://home.lamarzoccousa.com/introducing-creme-blue-brushed-steel/) also suggests muted blue or a brushed steel finish. Keep the cradle on a dry section of counter away from the steam wand, cup warmer and splash path. Route power to the side without putting tension on the connector. No attachment to the machine is needed.

## Print the Core2 cradle

[STL](core2-cradle.stl) · [parametric source](cradle.py). The stock case stays on the board. The 44 mm wide cradle leaves the sides open. An 18° rear lean, 17.3 mm slot and low front lip suit a nominal 16.5 mm case. Footprint about 56 × 44 mm. Measure your actual unit, including bottom modules and pads. Verify the buttons, cable and side openings before the final print.

1. Start with the STL in its supplied orientation, flat side on the bed. No support should be necessary. Try 0.2 mm layers, three perimeters and 20% infill.
2. For a quick fit gauge, generate a 10 mm wide slice with the command below. Check seating without forcing the unit. Adjust thickness or total clearance to suit.
3. Print the full width and add thin nonslip feet. Check that tapping the upper corners cannot tip it. The file passed digital solid checks. Physical stability and tolerances are untested.

From the repository root with Python 3.14, in a separate modeling environment

```sh
mkdir -p .local
python3.14 -m venv .venv-cad
.venv-cad/bin/pip install -r hardware/requirements.txt
.venv-cad/bin/python hardware/cradle.py --width 10 --output .local/fit.stl
.venv-cad/bin/python hardware/cradle.py --thickness 16.5 --width 44 --tilt 18
```
