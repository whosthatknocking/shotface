# Computer check and standalone Raspberry Pi

## Check the Micra first

Use a nearby Bluetooth-capable Mac or Linux computer. If this computer already has a verified pairing, skip to [Live dashboard](#live-dashboard). For a new setup, install Python 3.13 or 3.14. On Raspberry Pi OS use `python3` after checking its version. With uv installed, the following works from the project root.

```sh
cd ~/Workspace/shotface
export UV_CACHE_DIR="$PWD/.local/uv"
uv venv --python 3.14 .venv
uv pip install --python .venv/bin/python -r requirements.txt
.venv/bin/python shotface.py scan
```

Alternatively use `python3 -m venv .venv` followed by `.venv/bin/python -m pip install -r requirements.txt`. If macOS asks for Bluetooth access, grant it to the terminal you use for the check. Pause other Bluetooth readers. Identify your own machine from the scan and substitute its listed address below. macOS may show a UUID specific to this computer.

```sh
.venv/bin/python shotface.py pair YOUR_LISTED_ADDRESS
```

When prompted by the pairing command, use the **Linea Micra** section of [La Marzocco’s Bluetooth guide](https://www.lamarzocco.com/it/en/app/support/bluetooth-connection-setup/). The client reads the pairing value locally in pairing mode and checks the connection. It saves the verified machine under `.local/machine.json` with owner-only file permissions. This file is unencrypted and ignored by Git. Keep it private. To forget the pairing, stop the service and remove only that local file. Pair independently on the final host.

If the Micra returns no pairing key, see the [Micra pairing findings](validation.md#micra-pairing-findings) and try [optional account setup](#optional-account-setup) with a supported login. Repeating the paddle sequence did not resolve an empty response on the tested machine.

## Live dashboard

From the project root, run the commands in sequence after pairing. Stop any other Shotface server or Bluetooth reader first. On a paired host you can start `serve` directly.

```sh
.venv/bin/python shotface.py probe
.venv/bin/python shotface.py serve
```

`probe` checks the shot counter subscription and machine mode, then disconnects. With the machine awake and idle it also tries to read the coffee target and water status. `None` means a reading was unavailable or skipped, which is expected in standby. A failed subscription or mode read gives a nonzero exit status. A successful check does not measure shot timing.

`serve` keeps the Bluetooth connection open. Open the [live panel](http://127.0.0.1:8743/). The dashboard and its read-only event stream are accessible only on this computer. Monitoring works offline and skips water checks. Closing the browser tab leaves the server running. Use Ctrl-C in the server terminal to release the connection.

| Display | What to expect |
|---|---|
| Standby | The clock and date appear automatically. Tap to inspect the timer. A lost connection shows link status. |
| Coffee | Tap to switch both temperatures between °C and °F. A dash means no reading is available. After wake or reconnection the next boiler status check fills missing temperatures for enabled boilers. Live updates take priority. |
| Steam | Tap to view the coffee target, then tap again for live steam temperature. |
| Timer | Automatic timing takes priority. A short run can start the timer and end without a confirmed result. Tap the digits when idle to start or stop a manual timer. |
| Shots | Tap while idle for the last five machine-confirmed durations, newest first. The count stops at five. Refreshing the page preserves these results. Restarting the server clears them. Manual runs and recognized flushes stay out of this list. |

Tap the top-right connection status to show the clock. Tap **linea micra** to cycle the header finish. See the [live timer test](validation.md#live-timer-check-on-the-mac) for the results and remaining checks.

Unpaired mode still offers a clock and manual timer. For a simulation, use [the demo route](http://127.0.0.1:8743/?demo) or open `web/index.html` from a local copy. The demo uses sample readings and adds simulated shots to its own temporary history. A paired server continues monitoring while a demo tab is open.

## Optional account setup

This option requires the **sign-in username and password for the La Marzocco machine app**. Use an email address if that is how you sign in to the app. A US store account alone does not establish access to the Micra. Apple, Google and email invitation links cannot sign in through this client. Never enter your email provider or social account password. For a forgotten La Marzocco password, use the official app's **Forgot password?** option.

**If you originally used Continue with Google**, use **Forgot password?** in the La Marzocco machine app with the exact email linked to that Google sign-in. Set a La Marzocco password, then confirm you can sign in to the app using that email and password and still see the Micra. Use those same two values in Shotface. This worked for the tested account without transferring the machine. The reset applies to La Marzocco. Leave the Google password unchanged.

[La Marzocco's invitation guide](https://support-iot.lamarzocco.com/faq/) explains how **Machine Users** shares access. An invited user must sign in or register with the invited email in the official app. Confirm the Micra appears there first. An invitation can grant control of the machine. Only use an address you trust. Whether a shared account receives a Bluetooth key is unverified.

Leave the Micra powered on and close the app. From a private terminal on the computer that will monitor the machine, run

```sh
.venv/bin/python shotface.py pair --account YOUR_LISTED_ADDRESS
```

Enter your app username and password at the prompts. Password input is hidden. Keep credentials out of command arguments, chat, files and logs. This option requires internet access during setup. It uses the unofficial [pylamarzocco client](https://github.com/zweckj/pylamarzocco#obtaining-the-bluetooth-token) to register a fresh client, sign in to La Marzocco and list linked devices. If sign-in is rejected, Shotface has not yet checked the machine list. After sign-in, Shotface requires one serial number matching the selected Micra's Bluetooth name. If the list has no Bluetooth key, Shotface reads that machine's settings and verifies the serial again. An empty key in both places stops setup without replacing an existing pairing. See [next steps for a missing Bluetooth key](pairing.md#next-steps-for-a-missing-bluetooth-key).

If account setup stops, check the stage and status in Terminal. **HTTP 401** means the service could not authenticate the request. **HTTP 403** means it denied access. Neither identifies the exact cause. A pending policy notice has a separate message. Review any notices in the official app before retrying. For troubleshooting, share only the stage and status code.

For **Account sign-in failed (HTTP 401)**, first confirm how you sign in to the official machine app. If only **Continue with Google** or **Sign in with Apple** works, stop password attempts in Shotface. Entering the same email in the username field cannot start a social sign-in. Keep the existing machine pairing and Wi-Fi settings. See the [client comparison and test results](validation.md#account-sign-in-findings).

Shotface reads the machine mode over Bluetooth before saving the address and pairing key in the same private file as direct pairing. Account credentials and the client registration key are not saved locally. A failed verification leaves any previous pairing intact. After success, continue to the [live dashboard](#live-dashboard). The computer pairing does not configure the ESP32.

## Deploy on the Pi

1. Use Raspberry Pi OS Desktop 64-bit Trixie with desktop autologin, the correct local timezone and Bluetooth enabled. A Pi 4 needs network time after a cold boot unless you add a battery-backed RTC. Confirm the clock before disconnecting networking.
2. With power disconnected, fit the Waveshare kit using the Pi 4B section of the [display wiki](https://www.waveshare.com/wiki/4.3inch_DSI_LCD). Use the DSI display connector, supplied power arrangement and correct ribbon orientation. Follow the revision-specific Trixie instructions. Confirm 800 × 480 landscape and touch before starting Chromium.
3. Copy the repository to `~/Workspace/shotface` on the Pi, omitting private settings, virtual environments and caches. Install the OS packages, then repeat the check above using the Pi’s Python 3.13 and Bluetooth adapter.

```sh
sudo apt update
sudo apt install python3-venv bluez chromium curl
```

4. Stop the foreground server. From the project root install the user service and add one [labwc kiosk autostart](https://www.raspberrypi.com/tutorials/how-to-use-a-raspberry-pi-in-kiosk-mode/) entry.

```sh
mkdir -p ~/.config/systemd/user ~/.config/labwc
cp deploy/shotface.service ~/.config/systemd/user/
systemctl --user daemon-reload
systemctl --user enable --now shotface.service
entry='"$HOME/Workspace/shotface/deploy/kiosk.sh" &'
touch ~/.config/labwc/autostart
grep -Fqx "$entry" ~/.config/labwc/autostart || printf '\n%s\n' "$entry" >> ~/.config/labwc/autostart
```

Disable screen blanking in desktop settings for a continuously visible clock. Log out and back in. Alt-F4 exits the kiosk. Check service logs with `journalctl --user -u shotface.service -n 40`. To undo autostart remove the line containing `shotface/deploy/kiosk.sh` and run `systemctl --user disable --now shotface.service`.
