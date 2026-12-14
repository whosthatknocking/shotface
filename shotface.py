"""Shotface • read-only Linea Micra monitor. Optional account setup, local monitoring."""
import argparse
import asyncio
from contextlib import suppress
import getpass
import json
import logging
import os
from pathlib import Path
import re
import sys
import tempfile
import time
import uuid
import warnings

from aiohttp import ClientSession, TraceConfig, web
from pylamarzocco import LaMarzoccoBluetoothClient as Client, LaMarzoccoCloudClient
from pylamarzocco.const import BluetoothBrewingState as Brew, BoilerType, MachineMode
from pylamarzocco.exceptions import AuthFail, BluetoothAuthenticationFailed, PolicyAcceptanceRequired
from pylamarzocco.util import generate_installation_key

CONFIG = Path(__file__).resolve().parent / ".local" / "machine.json"
WEB = Path(__file__).resolve().parent / "web"
STALE = 8  # seconds without another brewing update


def valid_temperature(value):
    return value is not None and -50 <= value <= 250


class Panel:
    def __init__(self, now=time.monotonic):
        self.now = now
        self.history = []
        self.listeners = set()
        self.revision = 0
        self.discard_result = False
        self.connection(False, "Searching")

    def connection(self, connected, reason="Reconnecting"):
        self.revision += 1
        self.link = "Bluetooth" if connected else reason
        self.mode = None
        self.clear_readings()
        self.finish()
        self.emit()

    def clear_readings(self):
        self.coffee = self.steam = self.target = None

    def finish(self):
        self.start = self.updated = None
        self.cleaning = False

    def set_mode(self, mode):
        if mode != self.mode:
            self.revision += 1
        self.mode = mode
        if mode == MachineMode.STANDBY:
            self.finish()
            self.clear_readings()

    def telemetry(self, value):
        if value.machine_mode is not None:
            self.set_mode(value.machine_mode)
        if self.mode != MachineMode.STANDBY:
            if valid_temperature(value.coffee_boiler_temperature):
                self.coffee = value.coffee_boiler_temperature
            if valid_temperature(value.steam_boiler_temperature):
                self.steam = value.steam_boiler_temperature
        self.emit()

    def shot(self, event):
        now = self.now()
        self.expire(now)
        self.revision += 1
        if event.state == Brew.BREWING:
            if event.timer_value is not None and not 0 <= event.timer_value < 3600:
                return
            self.discard_result = False
            self.mode = MachineMode.BREWING_MODE
            self.cleaning = False
            candidate = now - (event.timer_value or 0)
            self.start = candidate if self.start is None else min(candidate, self.start)
            self.updated = now
        elif event.state == Brew.BACKFLUSHING:
            self.finish()
            self.mode = MachineMode.BREWING_MODE
            self.discard_result = True
            self.cleaning = True
            self.updated = now
        else:
            # Only a confirmed duration goes into history. A flush can look
            # exactly like a shot until the stop packet arrives.
            duration = event.final_shot_time
            if event.state == Brew.FLUSHED:
                self.discard_result = True
            if (event.state == Brew.BREWING_STOPPED and not self.discard_result
                    and duration is not None and 0 < duration < 3600):
                self.history = [duration, *self.history[:4]]
            self.finish()
        self.emit()

    def expire(self, now):
        if self.updated is not None and now - self.updated > STALE:
            self.finish()

    def snapshot(self):
        now = self.now()
        self.expire(now)
        return dict(link=self.link, mode=self.mode, coffee=self.coffee, steam=self.steam,
                    target=self.target, history=self.history,
                    elapsed=None if self.start is None else now - self.start,
                    cleaning=self.cleaning)

    def emit(self):
        for listener in self.listeners:
            listener.set()


async def refresh(panel, client, *, probe=False) -> str | None:
    """Refresh mode and boilers. Only the one-shot probe requests water status."""
    revision = panel.revision
    mode = await client.get_machine_mode()
    panel.expire(panel.now())
    if panel.revision != revision or panel.start is not None or panel.cleaning:
        return
    panel.set_mode(mode)
    panel.emit()
    if panel.mode == MachineMode.STANDBY:
        return
    revision = panel.revision
    try:
        boilers = await client.get_boilers()
    except BluetoothAuthenticationFailed:
        raise
    except Exception:
        boilers = []  # An unavailable setpoint must not stop the live timer.
    if revision != panel.revision:
        return
    panel.target = None
    for boiler in boilers:
        if boiler.id == BoilerType.COFFEE and valid_temperature(boiler.target):
            panel.target = float(boiler.target)
        # A warm machine can go minutes without a temperature notification.
        # Seed missing readings only, preserving any newer live values.
        if not boiler.is_enabled or not valid_temperature(boiler.current) or boiler.current <= 0:
            continue
        if boiler.id == BoilerType.COFFEE and panel.coffee is None:
            panel.coffee = float(boiler.current)
        elif boiler.id == BoilerType.STEAM and panel.steam is None:
            panel.steam = float(boiler.current)
    panel.emit()
    if not probe:
        return
    try:
        plumbed = await client.get_plumbed_in()
        if revision != panel.revision:
            return
        if plumbed:
            return "Mains"
        tank_ok = await client.get_tank_status()
        if revision == panel.revision:
            return "OK" if tank_ok else "Refill"
    except BluetoothAuthenticationFailed:
        raise
    except Exception:
        return None  # Water is optional even for the diagnostic.


async def devices():
    return await asyncio.wait_for(Client.discover_devices(), timeout=25)


async def select_device(address):
    for device in await devices():
        if device.address.casefold() == address.casefold():
            return device
    raise LookupError("Selected device was not found")


class PairingError(Exception):
    """An actionable pairing error with no private data."""


def bluetooth_key(value):
    return (value or "").strip(" \t\r\n\x00")


async def account_token(device):
    match = re.fullmatch(r"MICRA_([A-Za-z0-9]+)", device.name or "", re.IGNORECASE)
    if not match:
        raise PairingError("Cannot identify a Micra serial number from the Bluetooth name.")
    if not sys.stdin.isatty() or not sys.stdout.isatty():
        raise PairingError("Use an interactive terminal for account sign-in.")
    print("This setup registers a client with La Marzocco. Your login will not be saved.\n"
          "Use a La Marzocco account with a password and access to this Micra.\n"
          "Email invitations share access. They cannot sign you in here.\n"
          "Never enter an Apple, Google or email provider password. Ctrl-C cancels.")
    username = input("La Marzocco sign-in username (email only if used to sign in): ").strip()
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        try:
            password = getpass.getpass("La Marzocco password (hidden): ")
        except getpass.GetPassWarning:
            raise PairingError("Cannot hide password input. Use a private terminal.") from None
    if not username or not password:
        raise PairingError("Sign-in cancelled. Both fields are required.")

    # The SDK raises AuthFail for both 401 and 403. Keep only the status code.
    status = None

    async def record_status(_session, _context, params):
        nonlocal status
        status = params.response.status

    trace = TraceConfig()
    trace.on_request_end.append(record_status)

    # The SDK may include device details in logs for unrecognized account entries.
    previous = logging.root.manager.disable
    logging.disable(logging.CRITICAL)
    stage = "Client registration"
    try:
        async with asyncio.timeout(45), ClientSession(trace_configs=[trace]) as session:
            cloud = LaMarzoccoCloudClient(
                username=username, password=password, client=session,
                installation_key=generate_installation_key(str(uuid.uuid4())))
            await cloud.async_register_client()
            stage = "Account sign-in"
            await cloud.async_get_access_token()
            stage = "Machine list"
            things = await cloud.list_things()
            serial = match[1].casefold()
            matches = [thing for thing in things if thing.serial_number.casefold() == serial]
            if len(matches) != 1:
                raise PairingError("No unique match for this Micra. Check the machine linked in the app.")
            machine = matches[0]
            token = bluetooth_key(machine.ble_auth_token)
            if not token:
                stage = "Machine settings"
                print("Micra matched. Checking its settings for a Bluetooth key.")
                settings = await cloud.get_thing_settings(machine.serial_number)
                if settings.serial_number.casefold() != serial:
                    raise PairingError("Machine settings do not match the selected Micra.")
                token = bluetooth_key(settings.ble_auth_token)
            if not token:
                raise PairingError("No Bluetooth key in the machine list or settings. "
                                   "Check Bluetooth setup in the La Marzocco app.")
            return token
    except PairingError:
        raise
    except PolicyAcceptanceRequired:
        raise PairingError("Review the pending policy in the La Marzocco app first.") from None
    except AuthFail:
        if status == 401:
            raise PairingError(f"{stage} failed (HTTP 401). La Marzocco could not authenticate "
                               "the request.") from None
        if status == 403:
            raise PairingError(f"{stage} failed (HTTP 403). La Marzocco denied access. "
                               "Check the app for account notices.") from None
        raise PairingError(f"{stage} was rejected by La Marzocco. Check access in the app.") from None
    except Exception as error:
        raise PairingError(f"{stage} failed ({type(error).__name__}). "
                           "Check internet access and the La Marzocco app.") from None
    finally:
        logging.disable(previous)


async def pair(address, account=False):
    device = await select_device(address)
    print(f"Selected {device.name}.")
    if account:
        token = await account_token(device)
    else:
        input("Put your Micra in pairing mode. Press Return when ready, or Ctrl-C to cancel. ")
        token = bluetooth_key(await Client.read_token(device))
        if not token:
            raise PairingError("Micra returned no pairing key. Retry in pairing mode or "
                               "use pair --account with the same address.")
    client = Client(device, token)
    try:
        await client.get_machine_mode()  # verify before replacing a working pairing
    except BluetoothAuthenticationFailed:
        raise PairingError("Micra rejected the Bluetooth key. Check the linked machine in the app.") from None
    finally:
        await client.disconnect()
    CONFIG.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=CONFIG.parent) as staging:
        pending = Path(staging) / CONFIG.name
        pending.touch(mode=0o600, exist_ok=False)
        pending.write_text(json.dumps({"address": device.address, "token": token}))
        os.replace(pending, CONFIG)
    print("Paired. Run 'python shotface.py probe' to check the subscription.")


async def monitor(panel, config, probe=False):
    while True:
        client = None
        terminal_status = None
        try:
            device = await select_device(config["address"])
            client = Client(device, config["token"])
            subscribed = await asyncio.wait_for(
                client.start_shot_counter(panel.shot, panel.connection, panel.telemetry), 45)
            if not subscribed:
                terminal_status = "No shot counter"
                print("Shot counter unavailable. Check firmware. Manual timing only.", flush=True)
                return False
            print("Shot counter subscribed.", flush=True)
            failures = 0
            while client.shot_counter_active:
                try:
                    water = await asyncio.wait_for(refresh(panel, client, probe=probe), 20)
                    failures = 0
                except BluetoothAuthenticationFailed:
                    raise
                except Exception:
                    failures += 1
                    if probe or failures >= 3:
                        raise
                    panel.clear_readings()
                    panel.emit()
                if probe:
                    if panel.mode is None or not client.shot_counter_active:
                        print("Machine status unavailable. Check the Bluetooth connection.", flush=True)
                        return False
                    print("Mode:", panel.mode, "Coffee target:", panel.target,
                          "Water:", water, flush=True)
                    return True
                for _ in range(30):
                    await asyncio.sleep(1)
                    if not client.shot_counter_active:
                        break
        except BluetoothAuthenticationFailed:
            terminal_status = "Pair again"
            print("Pairing rejected. Pair again and restart Shotface.", flush=True)
            return False
        except Exception as exc:
            print(f"Bluetooth unavailable ({type(exc).__name__}).", flush=True)
        finally:
            if client:
                with suppress(Exception):
                    await asyncio.wait_for(client.disconnect(), 8)
            # The library can report a generic disconnect during cleanup.
            if terminal_status:
                panel.connection(False, terminal_status)
        panel.connection(False, "Offline")
        if probe:
            return False
        await asyncio.sleep(5)


def app_for(panel, config=None):
    app = web.Application()
    stopping = asyncio.Event()

    async def shutdown(_app):
        stopping.set()
        panel.emit()

    app.on_shutdown.append(shutdown)

    async def events(request):
        stream = web.StreamResponse(headers={
            "Content-Type": "text/event-stream", "Cache-Control": "no-store"})
        await stream.prepare(request)
        changed = asyncio.Event()
        panel.listeners.add(changed)
        try:
            while not stopping.is_set():
                changed.clear()
                payload = json.dumps(panel.snapshot(), allow_nan=False)
                await stream.write(f"data: {payload}\n\n".encode())
                with suppress(TimeoutError):
                    await asyncio.wait_for(changed.wait(), 1)
        except ConnectionError:
            pass
        finally:
            panel.listeners.discard(changed)
        return stream

    async def background(_app):
        task = asyncio.create_task(monitor(panel, config))
        yield
        task.cancel()
        with suppress(asyncio.CancelledError):
            await task

    async def asset(request):
        return web.FileResponse(WEB / (request.path[1:] or "index.html"),
                                headers={"Cache-Control": "no-cache"})

    if config:
        app.cleanup_ctx.append(background)
    for path in ("/", "/style.css", "/panel.js"):
        app.router.add_get(path, asset)
    app.router.add_get("/events", events)
    return app


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("scan")
    pairing = commands.add_parser("pair")
    pairing.add_argument("address")
    pairing.add_argument("--account", action="store_true",
                         help="sign in once with a La Marzocco username and password for a linked Micra")
    commands.add_parser("probe")
    commands.add_parser("serve").add_argument("--port", type=int, default=8743)
    args = parser.parse_args()
    if args.command == "scan":
        found = asyncio.run(devices())
        for device in found:
            print(device.name, device.address)
        if not found:
            raise SystemExit("No machines found. Check Bluetooth access and proximity.")
    elif args.command == "pair":
        asyncio.run(pair(args.address, args.account))
    else:
        panel = Panel()
        config = json.loads(CONFIG.read_text()) if CONFIG.exists() else None
        if args.command == "probe":
            if not config:
                raise SystemExit("Run scan and pair first.")
            raise SystemExit(0 if asyncio.run(monitor(panel, config, probe=True)) else 1)
        if not config:
            panel.connection(False, "Unpaired")
        web.run_app(app_for(panel, config), host="127.0.0.1", port=args.port)


if __name__ == "__main__":
    try:
        main()
    except PairingError as error:
        raise SystemExit(str(error)) from None
    except (KeyboardInterrupt, EOFError):
        raise SystemExit("Stopped.") from None
    except Exception as error:
        raise SystemExit(f"{type(error).__name__}. Check pairing mode and Bluetooth access.") from None
