#!/bin/sh
# Start from the logged-in Pi desktop, after labwc sets the Wayland environment.
set -eu
url=http://127.0.0.1:8743/
until curl --silent --fail --output /dev/null "$url"; do sleep 1; done
exec chromium --kiosk --noerrdialogs --disable-infobars --no-first-run \
  --user-data-dir="$HOME/Workspace/shotface/.local/chromium" "$url"
