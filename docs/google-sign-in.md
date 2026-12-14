# Google sign-in and Micra Bluetooth pairing

Research updated December 13, 2026. The Mac found the Micra over Bluetooth. Two different cloud clients stopped at account sign-in. Neither result establishes whether an authorized client can subscribe to the shot counter.

## Can Shotface use Continue with Google?

The [official app](https://support-iot.lamarzocco.com/faq/) supports Google sign-in. The [pylamarzocco 2.6.0 sign-in model](https://github.com/zweckj/pylamarzocco/blob/v2.6.0/src/pylamarzocco/models/_authentication.py#L23-L27) takes a username and password. A Google email address in that field cannot initiate Google sign-in. Never enter a Google password in Shotface.

I found no documented way for an independent desktop client to link a Google-backed La Marzocco account. The GitHub search covered the upstream README, 20 fork READMEs, related issues and the integrations below. This search cannot rule out a private partner program. A [2025 support reply reproduced by a Home Assistant user](https://github.com/home-assistant/core/issues/152010#issuecomment-3279841957) described the API as internal at that time.

### Comparable GitHub projects

| Project | What it demonstrates |
|---|---|
| [Home Assistant, La Marzocco](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/config_flow.py#L100-L125) | Uses the same password-based client. Its [documentation](https://www.home-assistant.io/integrations/lamarzocco/#prerequisites) excludes social logins. |
| [lamarzocco-mcp](https://github.com/EmilbMadsen/lamarzocco-mcp) | OAuth protects access to the MCP server. The machine account still requires a native password. |
| [Home Assistant, Home Connect](https://github.com/home-assistant/core/blob/dev/homeassistant/components/home_connect/application_credentials.py) | The appliance vendor supplies the authorization service and [developer registration](https://www.home-assistant.io/integrations/home_connect/). The user grants the client access in a browser. |
| [Home Assistant, Google Nest](https://github.com/home-assistant/core/blob/dev/homeassistant/components/nest/config_flow.py#L125-L155) | A registered [Device Access project](https://developers.google.com/nest/device-access/authorize) links an account to selected devices. Google sign-in alone does not grant device access. |

### What an upstream extension needs

Before implementing anything, ask La Marzocco whether it offers a registered desktop authorization flow that supports Google-linked users and grants access to the selected machine's Bluetooth setup. [Google requires the receiving service to check which client an ID token was issued for](https://developers.google.com/identity/gsi/web/guides/verify-google-id-token). Registering a Google client for Shotface alone would leave that service-side requirement unmet.

If a supported flow becomes available, keep browser interaction in the Python setup tool. Use the vendor's documented authorization process, including [desktop browser and PKCE guidance](https://developers.google.com/identity/protocols/oauth2/native-app) where applicable. Keep the existing password path available. Test cancellation, denied access, expired authorization, wrong-machine selection and missing Bluetooth access. Only save a pairing after the Micra confirms it. No Google sign-in logic needs to run on the ESP32.

## Why direct Bluetooth pairing stopped

| Stage | Observation | Interpretation |
|---|---|---|
| Discovery and connection | The Mac selected the Micra and completed a Bluetooth read. | The radio was reachable during the test. Discovery alone does not confirm pairing mode. |
| Initial pairing | [Shotface](../shotface.py) received no usable value after stripping null padding. The original bytes were never logged. | No machine authentication was attempted on this path. There is no evidence that repeating the paddle sequence would fix it. |
| Account setup | Python and Go received HTTP 401 before device lookup. | The account's Bluetooth key availability is unknown. This failure is separate from the local read. |
| Shot timing | No verified pairing exists. | Subscription, live telemetry and shot timing still need a bench test. |

The [manufacturer's pairing procedure](https://www.lamarzocco.com/it/en/app/support/bluetooth-connection-setup/) finishes in the official app. The [library guide](https://pypi.org/project/pylamarzocco/2.6.0/) describes a direct read. The Mac and [ESP32 firmware](../firmware/src/main.cpp) use the same Bluetooth characteristic for it. In a closely matching [Apollo2 report](https://github.com/mlsorensen/Apollo2/issues/1#issuecomment-5398613072), the maintainer found the read was part of a multi-step exchange and removed automatic retrieval. The [owner later reported success](https://github.com/mlsorensen/Apollo2/issues/1#issuecomment-5738528944) with revised setup. This is the strongest lead for the empty read. It does not identify a gateway 7.5.6 regression or prove how every Micra behaves.

## Next checks

1. Preserve the working Google login, Wi-Fi configuration and existing machine pairing. Ask [La Marzocco support](https://support-iot.lamarzocco.com/faq/) whether a native password can be added to the same account while retaining Google sign-in. [ALYT reports this works through password reset](https://developers.alyt.com/connectors/la_marzocco.html). Home Assistant recommends a separate account and transfer. The manufacturer has not confirmed equivalent behavior for this account.
2. If needed, the owner can test [an invitation to a second account they control](pi.md#optional-account-setup). Confirm that account can sign in with a La Marzocco password and see the Micra in the official app. An invitation can grant control. Its Bluetooth permissions are unverified.
3. After successful sign-in, compare the selected machine's list entry and settings, as Home Assistant does in [initial setup](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/config_flow.py#L282-L305) and [settings refresh](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/__init__.py#L149-L201). Shotface currently checks only the list. Test a settings fallback with simulated data first. Never log pairing values.
4. With a verified pairing, run the [computer probe](pi.md#check-the-micra-first) and verify an actual extraction. The board still needs its own supported setup path. A computer pairing alone does not configure it.
