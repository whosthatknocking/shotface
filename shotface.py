"""Shotface • read-only Linea Micra monitor. No cloud or machine controls."""
import argparse
import asyncio
from contextlib import suppress
import json
import os
from pathlib import Path
import tempfile
import time

from aiohttp import web
from pylamarzocco import LaMarzoccoBluetoothClient as Client
from pylamarzocco.const import BluetoothBrewingState as Brew, BoilerType, MachineMode
from pylamarzocco.exceptions import BluetoothAuthenticationFailed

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
        self.coffee = self.steam = self.target = self.water = None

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
                    target=self.target, water=self.water, history=self.history,
                    elapsed=None if self.start is None else now - self.start,
                    cleaning=self.cleaning)

    def emit(self):
        for listener in self.listeners:
            listener.set()


async def refresh(panel, client):
    """Slow, optional status reads. Shot timing always comes from notifications."""
    revision = panel.revision
    mode = await client.get_machine_mode()
    panel.expire(panel.now())
    if panel.revision != revision or panel.start is not None or panel.cleaning:
        return
    panel.set_mode(mode)
    panel.emit()
    if panel.mode != MachineMode.STANDBY:
        revision = panel.revision
        target = water = None
        with suppress(Exception):
            boilers = await client.get_boilers()
            for boiler in boilers:
                if boiler.id == BoilerType.COFFEE and valid_temperature(boiler.target):
                    target = float(boiler.target)
        if revision != panel.revision:
            return
        with suppress(Exception):
            if await client.get_plumbed_in():
                water = "Mains"
            else:
                water = "OK" if await client.get_tank_status() else "Refill"
        if revision != panel.revision:
            return
        panel.target, panel.water = target, water
    panel.emit()


async def devices():
    return await asyncio.wait_for(Client.discover_devices(), timeout=25)


async def select_device(address):
    for device in await devices():
        if device.address.casefold() == address.casefold():
            return device
    raise LookupError("Selected device was not found")


async def pair(address):
    device = await select_device(address)
    print(f"Selected {device.name}. Put your Micra in pairing mode.")
    input("Press Return when it is ready, or Ctrl-C to cancel. ")
    token = (await Client.read_token(device)).strip("\x00")
    if not token:
        raise ValueError("Missing pairing token")
    client = Client(device, token)
    try:
        await client.get_machine_mode()  # verify before replacing a working pairing
    finally:
        await client.disconnect()
    CONFIG.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode="w", dir=CONFIG.parent, delete=False) as f:
        json.dump({"address": device.address, "token": token}, f)
    os.replace(f.name, CONFIG)
    print("Paired. Run 'python shotface.py probe' to check automatic timing.")


async def monitor(panel, config, probe=False):
    while True:
        client = None
        try:
            device = await select_device(config["address"])
            client = Client(device, config["token"])
            subscribed = await asyncio.wait_for(
                client.start_shot_counter(panel.shot, panel.connection, panel.telemetry), 45)
            if not subscribed:
                panel.connection(False, "No shot counter")
                print("Shot counter unavailable. Check firmware. Manual timing only.", flush=True)
                return False
            print("Shot counter subscribed. Check a normal shot and standby.", flush=True)
            failures = 0
            while client.shot_counter_active:
                try:
                    await asyncio.wait_for(refresh(panel, client), 20)
                    failures = 0
                except BluetoothAuthenticationFailed:
                    raise
                except Exception:
                    failures += 1
                    if failures >= 3:
                        raise
                    panel.clear_readings()
                    panel.emit()
                if probe:
                    print("Mode:", panel.mode, "Coffee target:", panel.target,
                          "Water:", panel.water, flush=True)
                    return True
                for _ in range(30):
                    await asyncio.sleep(1)
                    if not client.shot_counter_active:
                        break
        except BluetoothAuthenticationFailed:
            panel.connection(False, "Pair again")
            print("Pairing rejected. Pair again and restart Shotface.", flush=True)
            return False
        except Exception as exc:
            print(f"Bluetooth unavailable ({type(exc).__name__}).", flush=True)
        finally:
            if client:
                with suppress(Exception):
                    await asyncio.wait_for(client.disconnect(), 8)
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
        return web.FileResponse(WEB / (request.path[1:] or "index.html"))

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
    commands.add_parser("pair").add_argument("address")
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
        asyncio.run(pair(args.address))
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
    except Exception as error:
        raise SystemExit(f"{type(error).__name__}. Check pairing mode and Bluetooth access.") from None
