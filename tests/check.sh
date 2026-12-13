#!/bin/sh
# Exercise both board targets and all offline tests without connecting hardware.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .local
for target in core2 waveshare175c; do
    firmware/build.sh "$target"
done
for test in timer packets controls dial; do
    echo "Checking $test"
    c++ -std=c++17 -Wall -Wextra -Werror -I firmware/.pio/libdeps/waveshare175c/ArduinoJson/src \
        "tests/$test.cpp" -lz -o ".local/$test"
    ".local/$test"
done
.venv-esp/bin/python tests/usb.py
.venv/bin/python -m unittest discover -s tests
.venv/bin/python tests/browser.py
.venv/bin/python tests/round_browser.py
sh -n deploy/kiosk.sh
.venv/bin/python tests/docs.py
test -s .local/platformio/build/core2/firmware.bin
test -s .local/waveshare/build/waveshare175c/firmware.factory.bin
if [ -x .venv-cad/bin/python ]; then
    .venv-cad/bin/python hardware/cradle.py --output .local/check-cradle.stl
    cmp .local/check-cradle.stl hardware/core2-cradle.stl
    .venv-cad/bin/python hardware/cradle.py --width 10 --output .local/fit.stl
fi
echo "Offline checks passed"
