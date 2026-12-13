"""Exercise the USB setup protocol without opening a serial device."""
from pathlib import Path
import sys
from unittest.mock import patch
import json
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "firmware"))
import setup_usb


def exchange(args, reply):
    with patch.object(setup_usb.serial, "Serial") as serial, \
            patch.object(setup_usb.time, "sleep"), \
            patch.object(setup_usb, "getpass", return_value='test "sample"'), \
            patch("builtins.input", return_value="test-network"), \
            patch.object(sys, "argv", ["setup_usb.py", "mock", *args]):
        port = serial.return_value.__enter__.return_value
        port.readline.side_effect = [b"Clock set\n", reply]
        setup_usb.run()
        clock, command = [call.args[0] for call in port.write.call_args_list]
        time.strptime(clock.decode(), "time %H:%M:%S %Y-%m-%d\n")
        assert command.endswith(b"\n") and command.count(b"\n") == 1
        return command


config = exchange(["--wifi", "UTC0"], b"Network saved. Restart to apply.\n")
assert config.startswith(b"network ")
assert json.loads(config[8:]) == dict(ssid="test-network", password='test "sample"', tz="UTC0")
assert exchange(["--no-wifi"], b"Network removed. Restart to apply.\n") == b"no-network\n"


def pairing(replies, inputs):
    with patch.object(setup_usb.serial, "Serial") as serial, \
            patch.object(setup_usb.time, "sleep"), \
            patch("builtins.input", side_effect=inputs), \
            patch.object(sys, "argv", ["setup_usb.py", "mock", "--pair"]):
        port = serial.return_value.__enter__.return_value
        port.readline.side_effect = [b"Clock set\n", *replies]
        try:
            setup_usb.run()
        except SystemExit as error:
            return str(error)
        return [call.args[0] for call in port.write.call_args_list][1:]


scan = [b"MICRA sample  11:22:33:44:55:66\n", b"Scan complete\n"]
selection = ["11:22:33:44:55:66", ""]
assert pairing([*scan, b"Bluetooth\n"], selection) == [b"scan\n", b"pair 11:22:33:44:55:66\n"]
assert "Already paired" in pairing([b"Already paired\n"], [])
assert "No matching" in pairing(scan, ["unlisted"])
assert "Subscription failed" in pairing([*scan, b"Discovery failed\n"], selection)
