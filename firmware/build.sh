#!/bin/sh
# Run from any directory. Each platform owns its packages and build checksum.
set -eu
cd "$(dirname "$0")/.."
target=${1:-waveshare175c}
case "$target" in
    waveshare175c) tools=waveshare ;;
    core2) tools=platformio ;;
    *) echo "Usage: $0 [waveshare175c|core2] [pio run options]" >&2; exit 2 ;;
esac
if [ "$#" -gt 0 ]; then shift; fi
export PLATFORMIO_CORE_DIR="$PWD/.local/$tools"
export PLATFORMIO_BUILD_DIR="$PLATFORMIO_CORE_DIR/build"
export UV_CACHE_DIR="$PWD/.local/uv"
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
export PATH="$PWD/.venv-esp/bin:$PATH"
exec pio run -d firmware -e "$target" "$@"
