# Research and verification

## Why choose local Bluetooth?

[La Marzocco’s local mode announcement](https://home.lamarzoccousa.com/local-mode-smart-scheduling/) confirms BLE capability on the Micra. [Home Assistant’s integration](https://www.home-assistant.io/integrations/lamarzocco/) can keep a Bluetooth connection active while the machine is on for timely brewing events. Neither guarantees the notification stream on every firmware version.

The unofficial [pylamarzocco client](https://github.com/zweckj/pylamarzocco#bluetooth-shot-counter) documents the newer firmware’s shot counter, subscription replay, partial telemetry, possible single-client limit and cloud timing delay. Both Shotface implementations use BLE events, with local interpolation. The 30-second status refresh is independent of shot timing. Tenths of a second are display resolution. Timing accuracy is unmeasured.

[Strumento](https://github.com/felixrieseberg/strumento) is an MIT-licensed Core2 alternative with a [browser installer](https://felixrieseberg.github.io/strumento/), analog temperature dial and settings controls. It uses Wi-Fi and a La Marzocco account. Its author reports testing the Linea Mini and expects Micra compatibility. Shotface focuses on display-only use, direct local timing and a clock in standby. The Core2 hardware leaves both software options open. Installing a different firmware replaces the current application.

## Micra pairing findings

See [Micra Bluetooth pairing](pairing.md) for the limits of direct pairing and the next checks.

On December 13, 2026, a Mac discovered and connected to a Wi-Fi-connected Linea Micra with gateway 7.5.6 and main board 1.17. Repeated direct pairing attempts returned an empty value, including one immediately after the paddle sequence. The first successful account checks also returned no usable Bluetooth key.

**Mac result after re-pairing in the official app** · Shotface verified Bluetooth access and saved the pairing. A fresh `shotface.py probe` process used the saved pairing, subscribed to the shot counter and reported `StandBy`. After the probe disconnected, `shotface.py serve` reconnected and the browser displayed the date and a ticking standby clock.

**Live warm-up on the Mac** · The dashboard switched automatically to the idle timer when the Micra entered `BrewingMode`. Before the reconnect fix, the first steam notification (52°C) arrived about 20 seconds after the mode change and coffee (43°C) about 30 seconds after it. Both rose to 61°C and continued updating. Tapping Steam displayed the 93°C brew target and tapping again restored the steam reading.

**Warm reconnect on the Mac** · With both boilers hot, the coffee field stayed blank while the dashboard waited for a temperature change. The dashboard now uses the existing boiler status read to fill missing temperatures for enabled boilers. Newer notifications take priority. On reconnection, the browser showed 94°C coffee and 130°C steam. The separate probe reported a 93°C coffee target and water status `OK`. These are machine-reported values. Sensor accuracy remains unverified.

The [pylamarzocco 2.6.0 guide](https://pypi.org/project/pylamarzocco/2.6.0/#obtaining-the-bluetooth-token) describes reading a key in pairing mode. Both [the computer](../shotface.py) and [the ESP32](../firmware/src/main.cpp) rely on that read for direct pairing. In August 2026, [Apollo2's maintainer reported removing the same approach](https://github.com/mlsorensen/Apollo2/issues/1#issuecomment-5398613072) after finding that a Micra required a pairing exchange. The [owner later confirmed successful ESP32 pairing](https://github.com/mlsorensen/Apollo2/issues/1#issuecomment-5738528944) with Apollo2's revised setup. Their firmware version was unspecified. This makes a limitation of the direct read plausible. It does not establish that gateway 7.5.6 introduced the problem.

[La Marzocco's Local Mode](https://home.lamarzoccousa.com/?p=365335) allows the official app to reconnect over Bluetooth when Wi-Fi drops. It does not establish that a separate display can pair. Keep existing Wi-Fi and app settings intact. If direct pairing returns an empty value, the next check is [account setup on a computer](pi.md#optional-account-setup) with a supported login, followed by `probe` and a normal shot. A successful computer check still leaves ESP32 setup unverified. The board has no account setup path.

## Account sign-in findings

In the initial December 13, 2026 tests, client registration succeeded and **account sign-in returned HTTP 401**. The client stopped before listing machines. This result tells us nothing about the availability of a Bluetooth key or shot counter. In a separate loopback check with fictitious inputs, the installed library and Shotface distinguished a 401, a 403 and a pending-policy response. The account password reset described below later enabled sign-in.

[PyPI](https://pypi.org/project/pylamarzocco/2.6.0/) listed 2.6.0 as the latest release at the time. Its [cloud client](https://github.com/zweckj/pylamarzocco/blob/v2.6.0/src/pylamarzocco/clients/_cloud.py) maps a 401 to a generic authentication failure. Earlier fixes addressed [legacy sign-in in 2025](https://github.com/zweckj/pylamarzocco/issues/87), [expiry after a successful session](https://github.com/zweckj/pylamarzocco/issues/86) and [a 403 after sign-in](https://github.com/zweckj/pylamarzocco/issues/166). None establishes a fix for this result.

### Installation keys and sign-in

The [library requires an installation key](https://pypi.org/project/pylamarzocco/2.6.0/#generating-installation-key) for cloud sign-in. [Shotface](../shotface.py) generates one per account setup run and uses the same client for registration and sign-in. No user-supplied key file is needed. The 401 occurred while requesting the first account access token. The Bluetooth pairing key would come later, after listing the machines. Saving the installation key across runs is optional and has no demonstrated benefit for this 401.

The [US website](https://home.lamarzoccousa.com/my-account/) accepts a username or email. Shotface, Apollo2 and Strumento contact the same machine app service. All three send the identifier in a field called `username`. Both identifiers failed in the reported Shotface tests, so switching between them did not resolve the issue. A local test using a pseudo-terminal and fictitious input confirmed that Shotface preserved a mixed-case email with a plus sign and a password containing spaces, punctuation and Unicode. The Mac clock agreed with two independent HTTP dates within one second at the time of the check. These checks cannot establish why the live service rejected the earlier request.

| Client | Value as a comparison |
|---|---|
| [Home Assistant](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/manifest.json) | Uses the same library version. Its [setup form](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/config_flow.py) uses an email field for the username. |
| [Apollo2 LM Token](https://github.com/mlsorensen/Apollo2/blob/main/tools/lmtoken/pairing.go#L26-L40) | Its Go client creates a fresh installation key for each new session, as Shotface does for account setup. The [Mac app](https://github.com/mlsorensen/Apollo2/blob/main/tools/lmtoken/cmd/lmtoken-gui/main.go#L69-L102) asks for email. The [client](https://github.com/mlsorensen/Apollo2/blob/main/tools/lmtoken/token.go#L188-L203) reports a generic credentials error for a 401. The utility can provision a Bluetooth key. Stop before provisioning or changing the machine. |
| [Strumento](https://github.com/felixrieseberg/strumento/blob/main/src/lm_cloud.cpp#L221-L246) | Its ESP32 firmware [persists the installation identity](https://github.com/felixrieseberg/strumento/blob/main/src/lm_crypto.h#L21-L26) between boots. The [setup screen](https://github.com/felixrieseberg/strumento/blob/main/src/ui.cpp#L653-L654) asks for email. It reports sign-in failures by HTTP status. |
| [Homebridge La Marzocco](https://github.com/mweiden/homebridge-la-marzocco) | Separate implementation based on pylamarzocco. Its setup involves additional software and storing login details. |

### Independent cloud check

On December 13, 2026, a separate Mac diagnostic using [Apollo2's Go client](https://github.com/mlsorensen/Apollo2/blob/b7c0658cbae5adedd4fb06bdda921cd5a598f15e/tools/lmtoken/token.go#L238-L265) ran one interactive sign-in without loading Python or pylamarzocco. Registration returned HTTP 200. Sign-in returned HTTP 401. The sanitized log classified the response as a generic authentication error. No device list was requested, no machine command ran and no credentials were cached. The [cloud command reference](https://github.com/zweckj/pylamarzocco/blob/main/docs/cloud_commands.md) describes device commands that require an established session.

The official machine app also rejected the website credentials. Social sign-in worked. This makes a sign-in method mismatch the likely explanation for both 401 responses. Neither test client supports social sign-in. [Home Assistant documents the same limitation](https://www.home-assistant.io/integrations/lamarzocco/#prerequisites). The Go diagnostic is separate from the project and adds no runtime dependency.

**Resolution for this account** · The owner reset the La Marzocco app password using the exact email associated with Google sign-in. The Python client then signed in and matched the Micra. One subsequent attempt returned HTTP 401. After the owner re-paired the machine in the official app, the [computer pairing and subscription checks](pairing.md#bluetooth-test-results) passed.

## Live timer check on the Mac

During a short run on December 13, 2026, the browser displayed **Brewing** at 1.5 seconds, then returned to **Auto** at 0.0 seconds. The live feed stayed connected over Bluetooth and showed about 3.2 seconds between the start and stop events. The shot count stayed at zero. That behavior is consistent with a flush, though the feed did not expose the stop reason. This check verified automatic start and reset. A full extraction is still needed to verify the final duration and history entry. Measuring accuracy requires an independent timing reference.

## Bench checklist

The full checklist remains open for the Waveshare board. Use a normal coffee routine. Record observed results without serial numbers, addresses, credentials or raw packets.

| Check | Expected observation |
|---|---|
| Pair and subscribe | The intended device connects. A historical event does not start a new timer. |
| Standby and wake | Clock appears in standby. Timer panel opens on wake. Compare reported temperatures with the app where available. |
| Three shots | Record paddle and screen together on video. Compare start, stop and displayed results. Log timing error and pre-brew behavior for each shot. |
| Short flush | A provisional timer may start. A flush must not replace the last confirmed shot. |
| Disconnect during timing | No invented duration. Clock indicates a lost link. Recovery works and a manual timer is accessible. |
| Overnight | Check clock drift, brightness, wake timing and whether another app can still connect. |
| Physical fit | Check clearances, cable, feet, tap stability, radio reception and screen legibility at working distance. |

If subscription is unsupported, manual timing still works. Check official firmware availability before considering another transport. Neither build infers pressure, flow, dose or yield from elapsed time.

## Repeatable software checks

Set up [the firmware environment](../firmware/README.md) and [the computer environment](pi.md#check-the-micra-first) from the project root. The checks use a C++17 compiler, zlib, Python and Chromium. No physical board, pairing file, or Micra is needed. The initial setup and first builds download dependencies.

```sh
.venv/bin/python -m pip install playwright
export PLAYWRIGHT_BROWSERS_PATH="$PWD/.local/browsers"
.venv/bin/python -m playwright install chromium
tests/check.sh
```

For a uv environment use `uv pip install --python .venv/bin/python playwright` instead of the pip command. Keep the browser path exported on later runs, or set `CHROMIUM` to an installed Chromium executable and skip the browser download. If the optional [CAD environment](../hardware/README.md#print-the-core2-cradle) is installed, the suite also regenerates the full cradle and the narrow fit sample under `.local` and compares the STL to the committed file.

### Audit results · December 13, 2026

The offline suite passed, including 27 Python tests. It uses synthetic events and a simulated USB port. The [Mac checks](#micra-pairing-findings) used a real Micra in a separate session. The physical ESP32 checks remain open.

| Area | What was verified |
|---|---|
| Both ESP32 targets | PlatformIO built separate images. The 1.75C uses the 32 MB layout and qio_opi libraries. GFX 1.7.0 supports the Arduino-ESP32 3.3.9 SPI API. |
| ESP32 Bluetooth | Reviewed the service lookup against [NimBLE 2.3.6](https://github.com/h2zero/NimBLE-Arduino/blob/2.3.6/src/NimBLEClient.cpp). Connections explicitly populate the service cache. Simulated packets test split valve and time events, invalid values, clean cycles, missed updates and standby. |
| Controls | Native tests exercise bounce, presses held at startup, short and double presses, holds, pending presses during a shot, timer priority, menu controls, dimming and wake. |
| Display | The C++ renderer checks the round safe area, six finishes, all settings pages, charging and unavailable readings, clock position shifts, dates, leap day, New Year and time-zone conversion. Active frames are compared pixel by pixel after changing the clock, AM/PM and battery inputs. |
| Setup and computer dashboard | USB tests exercise setup replies, selected addresses and pairing failures. Python tests cover direct and account pairing, failed writes, diagnostic errors, temperature updates, delayed polling and shot events. Chromium checks both galleries, the three dashboard controls, late shot confirmations and a real loopback stream. |
| Documentation and hardware files | Local Markdown links and page assets resolve. The Core2 cradle was regenerated and compared with the checked-in STL. |

### Refresh the previews

Run these commands from the repository root after the suite succeeds. The first two regenerate the round screens and gallery screenshot. The third updates the rectangular examples.

```sh
.local/dial --capture
.venv/bin/python tests/round_browser.py --capture
.venv/bin/python tests/browser.py --capture
```

Check the [GitHub image gallery](gallery.md) and [interactive gallery](https://whosthatknocking.github.io/shotface/web/round.html) after deployment. Verify all six finishes, the last-shot link and the three settings pages. The dial should have no wall clock or battery gauge. Standby should show the time, date, status and sample battery percentage.

To rebuild the checked-in font atlas from the project root, use the commands below, then repeat the renderer and firmware builds. The generator checks the source digest. The original build used FreeType 2.13.2.

```sh
curl -fLsS https://raw.githubusercontent.com/google/fonts/main/ofl/barlowsemicondensed/BarlowSemiCondensed-SemiBold.ttf -o .local/barlow.ttf
.venv-esp/bin/python -m pip install freetype-py==2.5.1
.venv-esp/bin/python tools/font.py
```

### Still requires hardware

1. Confirm a centered dial, correct red color, no tearing and touch alignment at the 20-second scale mark, mode label, digits and boiler readings. Hold a finger on the center and check that one press causes one action.
2. Check the dimmer at 90 seconds, clock movement over a minute and optional blanking at 15 minutes. A tap should wake a blank screen. A brew must open the dial.
3. Cycle USB power. Verify the unset clock offline and time recovery on configured Wi-Fi. Confirm that loss of internet during an extraction has no effect on the shot timer.
4. Test both side buttons at idle, during a manual run and during an automatic shot. Verify that a PWR tap blanks only the display, a new shot wakes it and the first tap on a blank display cannot start a manual timer. Check that normal startup and hardware power behavior are intact.
5. Check the settings pages and persistence across reboot. Verify the night boundary at 22:00 and 07:00 and local date rollover in both date formats.
6. On a battery-equipped board, compare the gauge to the vendor demo and check the charging indication as USB power changes. On a battery-free board, verify that no percentage appears. Check ESP32 operation on battery separately. Runtime is unmeasured.
7. Complete the Micra bench checklist above with and without Wi-Fi. Check Bluetooth reconnection, backflush behavior and temperature reporting. No physical timing accuracy or service life has been established.
