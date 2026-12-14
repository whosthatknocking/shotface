# Micra Bluetooth pairing

**December 13, 2026** · **Mac pairing verified.** After the owner paired the Micra again in the La Marzocco app, Shotface completed account setup and verified the key over Bluetooth. We tested standby, wake, temperatures and a short timer run. A full extraction and the ESP32 setup remain untested.

## Account setup

Shotface uses the La Marzocco app username and password for optional [computer setup](pi.md#optional-account-setup). On the tested account, using **Forgot password?** in the official app with the email already linked to the machine enabled password sign-in with that email. The Micra stayed with the existing account.

## Bluetooth test results

| Stage | Observation | Interpretation |
|---|---|---|
| Discovery and connection | The Mac selected the Micra and completed a Bluetooth read. | The radio was reachable during the test. Discovery alone does not confirm pairing mode. |
| Initial pairing | [Shotface](../shotface.py) received no usable value after stripping null padding. The original bytes were never logged. | No machine authentication was attempted on this path. There is no evidence that repeating the paddle sequence would fix it. |
| Before re-pairing | The computer matched the Micra, but neither the list entry nor the settings supplied a usable Bluetooth key. | Cloud sign-in alone did not complete pairing. |
| After re-pairing in the official app | Account setup supplied a usable key and the Micra accepted it. | The computer saved a verified pairing. The diagnostic did not record which response supplied the key. |
| Reconnection | The read-only probe subscribed to the shot counter and reported `StandBy`. | Standby skips target temperature and water checks. No shot was observed. |
| Live Mac dashboard | `shotface.py serve` reconnected with the saved pairing. The browser showed the date and standby clock, then opened the timer automatically when the Micra woke. | The same Bluetooth connection worked across standby and wake. |
| Warm-up | The dashboard showed rising coffee and steam temperatures and a 93°C brew target. The Bluetooth reader reported water status `OK`, now available in diagnostics. | The timer stayed at zero in `BrewingMode` while the machine heated. |
| Short run | The timer started automatically, counted for about 3.2 seconds and reset to zero. Shot history remained empty. | Automatic start and reset worked. Saving a machine-confirmed duration still needs a full extraction. |
| Warm reconnect | The probe read the mode, 93°C coffee target and water status. After the probe released Bluetooth, the [live dashboard](pi.md#live-dashboard) reconnected and displayed 94°C coffee and 130°C steam. | The two boiler readings are separate from the target. Only the probe checks water. |

The [manufacturer's pairing procedure](https://www.lamarzocco.com/it/en/app/support/bluetooth-connection-setup/) finishes in the official app. The [library guide](https://pypi.org/project/pylamarzocco/2.6.0/) describes a direct read. The Mac and [ESP32 firmware](../firmware/src/main.cpp) use the same Bluetooth characteristic for it. In a closely matching [Apollo2 report](https://github.com/mlsorensen/Apollo2/issues/1#issuecomment-5398613072), the maintainer found the read was part of a multi-step exchange and removed automatic retrieval. The [owner later reported success](https://github.com/mlsorensen/Apollo2/issues/1#issuecomment-5738528944) with revised setup. This is the strongest lead for the empty read. It does not identify a gateway 7.5.6 regression or prove how every Micra behaves.

## Bluetooth setup after successful sign-in

When the selected machine's list entry lacks a Bluetooth key, Shotface now reads its settings and verifies the serial again. Compare Home Assistant's [initial setup](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/config_flow.py#L282-L305) and [settings refresh](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/__init__.py#L149-L201). Never log pairing values.

## Next steps for a missing Bluetooth key

1. If the app already controls the Micra and you want to preserve that setup, ask [La Marzocco support](https://support-iot.lamarzocco.com/home-machines/) about Bluetooth pairing before removing the machine. Include the gateway and main board versions. Keep credentials and keys private.
2. [Home Assistant's missing-key guidance](https://github.com/home-assistant/core/blob/dev/homeassistant/components/lamarzocco/strings.json#L259-L268) recommends removing the machine in the official app and adding it again. This temporarily interrupts app access and may require Wi-Fi setup. Have the network details available, keep the same account and follow [La Marzocco's Micra pairing instructions](https://www.lamarzocco.com/it/en/app/support/bluetooth-connection-setup/). On the tested Micra, account setup succeeded after re-pairing in the official app. No factory reset is part of this procedure.
3. Once the machine appears in the official app, close the app and repeat [Shotface account setup](pi.md#optional-account-setup) on the computer. If the key is still missing, stop and contact support before making further changes.
4. With a verified pairing, run the [computer probe](pi.md#check-the-micra-first) and verify an actual extraction. The ESP32 still requires separate pairing.
