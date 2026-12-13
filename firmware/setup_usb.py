"""Set the display clock, then optionally pair over the board's own radio."""
import argparse
from getpass import getpass
import json
import re
import time

import serial


def responses(port, seconds, stop):
    deadline = time.monotonic() + seconds
    found = set()
    while time.monotonic() < deadline:
        line = port.readline().decode(errors="replace").strip()
        if not line:
            continue
        print(line)
        match = re.search(r"([\da-fA-F]{2}(?::[\da-fA-F]{2}){5})$", line)
        if match:
            found.add(match[1].lower())
        if line in stop:
            return line, found
    return None, found


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port",help="USB serial port from pio device list")
    parser.add_argument("--pair",action="store_true",help="Pair an unpaired display")
    network = parser.add_mutually_exclusive_group()
    network.add_argument("--wifi", metavar="POSIX_TZ", help="1.75C only. Prompt for Wi-Fi to sync time")
    network.add_argument("--no-wifi", action="store_true", help="1.75C only. Remove Wi-Fi settings")
    args = parser.parse_args()
    command = None
    if args.wifi:
        ssid = input("2.4 GHz Wi-Fi name: ")
        password = getpass("Wi-Fi password: ")
        if not 0 < len(ssid.encode()) <= 32 or len(password.encode()) > 63 or len(args.wifi.encode()) > 90:
            parser.error("Check Wi-Fi name, password and POSIX time zone lengths.")
        config = json.dumps(dict(ssid=ssid, password=password, tz=args.wifi), ensure_ascii=False)
        command = f"network {config}\n".encode()
        if len(command) > 512:
            parser.error("Network configuration too long.")
    elif args.no_wifi:
        command = b"no-network\n"
    with serial.Serial(args.port,115200,timeout=0.25) as port:
        time.sleep(3)
        port.reset_input_buffer()
        port.write(time.strftime("time %H:%M:%S %Y-%m-%d\n").encode())
        if responses(port,30,{"Clock set"})[0] != "Clock set":
            raise SystemExit("No clock confirmation. Check the board and port.")
        if command:
            port.write(command)
            success = {"Network saved. Restart to apply.", "Network removed. Restart to apply."}
            if responses(port, 30, success | {"Network settings rejected"})[0] not in success:
                raise SystemExit("No network confirmation. Check the 1.75C firmware.")
        if not args.pair:
            return
        port.write(b"scan\n")
        scan, found = responses(port,12,{"Scan complete","Already paired"})
        if scan == "Already paired":
            raise SystemExit("Already paired. Omit --pair, or send forget over serial before pairing again.")
        if scan != "Scan complete":
            raise SystemExit("Scan timed out. Check the serial port and retry.")
        if not found:
            raise SystemExit("No Micra found. Check proximity, advertising and pairing state.")
        address = input("Enter your machine's listed Bluetooth address: ").strip().lower()
        if address not in found:
            raise SystemExit("No matching device selected.")
        input("Put that Micra in Bluetooth pairing mode, then press Return. ")
        port.write(f"pair {address}\n".encode())
        outcome, _ = responses(port,45,{"Bluetooth","Pair again","Check pairing",
                                        "No shot counter","Subscribe failed","Offline",
                                        "Discovery failed","Save failed","Already paired"})
        if outcome != "Bluetooth":
            raise SystemExit("Subscription failed. Check the display and pairing instructions.")


if __name__ == "__main__":
    run()
