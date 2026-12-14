import json
import unittest
from unittest.mock import AsyncMock, patch

from aiohttp.test_utils import make_mocked_request
from pylamarzocco.models import BluetoothBoilerDetails, BluetoothBrewingData, BluetoothMachineTelemetry

import shotface as sf


class PanelTest(unittest.TestCase):
    def setUp(self):
        self.t = 60
        self.p = sf.Panel(lambda: self.t)
        self.p.connection(True)

    def event(self, **values):
        packet = BluetoothBrewingData.from_dict(values)
        self.p.shot(packet.derive_state())

    def test_late_join_and_stop(self):
        self.event(BrewingUpdateGroup1Time=12.4, BrewingUpdateGroup1Ev=True)
        self.t += 1
        self.assertAlmostEqual(self.p.snapshot()["elapsed"], 13.4)
        self.event(BrewingUpdateGroup1Time=13, BrewingUpdateGroup1Ev=True)
        self.assertAlmostEqual(self.p.snapshot()["elapsed"], 13.4)
        self.event(BrewingStoppedGroup1Time=28.1)
        self.assertEqual(self.p.history, [28.1])
        self.assertIsNone(self.p.snapshot()["elapsed"])

    def test_flush_and_backflush(self):
        self.event(BrewingStartedGroup1DoseIndex="1")
        self.event(FlushStoppedGroup1Time=3.3)
        self.event(BrewingUpdateGroup1Backflush=True)
        self.assertTrue(self.p.snapshot()["cleaning"])
        self.event(BrewingStoppedGroup1Time=55)
        self.assertEqual(self.p.history, [])

    def test_short_run_preserves_the_last_confirmed_shot(self):
        self.event(BrewingStartedGroup1DoseIndex="1")
        self.event(BrewingStoppedGroup1Time=28.4)
        self.event(BrewingStartedGroup1DoseIndex="1")
        self.t += 1.5
        self.assertEqual(self.p.snapshot()["elapsed"], 1.5)
        self.event(FlushStoppedGroup1Time=3.2)
        self.assertIsNone(self.p.snapshot()["elapsed"])
        self.assertEqual(self.p.history, [28.4])
        self.event(BrewingStartedGroup1DoseIndex="1")
        self.event(BrewingUpdateGroup1Ev=False)
        self.event(BrewingStoppedGroup1Time=25.1)
        self.assertEqual(self.p.history, [25.1, 28.4])

    def test_standby_and_stale(self):
        self.event(BrewingStartedGroup1DoseIndex="0")
        self.t += 9
        self.assertIsNone(self.p.snapshot()["elapsed"])
        self.event(BrewingStartedGroup1DoseIndex="1")
        for data in [{"CoffeeBoiler1UpdateTemperature":93.2},{"SteamBoilerUpdateTemperature":123}]:
            self.p.telemetry(BluetoothMachineTelemetry.from_dict(data))
        self.assertEqual((self.p.coffee,self.p.steam),(93.2,123))
        self.p.telemetry(BluetoothMachineTelemetry.from_dict({"MachineMode":"StandBy"}))
        self.assertIsNone(self.p.snapshot()["elapsed"])
        self.assertIsNone(self.p.coffee)
        self.assertEqual(self.p.mode,"StandBy")

    def test_nonfinite_and_delayed_cleaning_stop(self):
        self.p.telemetry(BluetoothMachineTelemetry(coffee_boiler_temperature=float("nan"),
                                                  steam_boiler_temperature=float("inf")))
        self.event(BrewingUpdateGroup1Backflush=True)
        self.event(BrewingUpdateGroup1Ev=False)
        self.event(BrewingStoppedGroup1Time=42)
        self.assertEqual(self.p.history, [])
        self.assertIsNone(self.p.coffee)
        self.assertIsNone(self.p.steam)
        json.dumps(self.p.snapshot(), allow_nan=False)

    def test_stale_without_browser(self):
        self.event(BrewingStartedGroup1DoseIndex="0")
        self.t += 10
        self.event(BrewingStartedGroup1DoseIndex="1")
        self.assertEqual(self.p.snapshot()["elapsed"], 0)

    def test_disconnect_and_bounded_history(self):
        for i in range(7):
            self.event(BrewingStoppedGroup1Time=i+20)
        self.event(BrewingStartedGroup1DoseIndex="1")
        self.p.connection(False)
        self.assertEqual(self.p.history,[26,25,24,23,22])
        self.assertIsNone(self.p.snapshot()["elapsed"])


class IntegrationTest(unittest.IsolatedAsyncioTestCase):
    async def test_status(self):
        p = sf.Panel()
        client = AsyncMock()
        client.get_machine_mode.return_value = sf.MachineMode.BREWING_MODE
        client.get_boilers.return_value = [
            BluetoothBoilerDetails(id=sf.BoilerType.COFFEE, target=93, current=94, is_enabled=True),
            BluetoothBoilerDetails(id=sf.BoilerType.STEAM, target=128, current=130, is_enabled=True),
        ]
        client.get_plumbed_in.return_value = False
        client.get_tank_status.return_value = False
        await sf.refresh(p, client)
        self.assertEqual(p.target, 93)
        self.assertEqual((p.coffee, p.steam), (94, 130))
        self.assertNotIn("water", p.snapshot())
        client.get_plumbed_in.assert_not_awaited()
        client.get_tank_status.assert_not_awaited()
        self.assertEqual(await sf.refresh(p, client, probe=True), "Refill")
        client.get_tank_status.return_value = True
        self.assertEqual(await sf.refresh(p, client, probe=True), "OK")
        client.get_plumbed_in.return_value = True
        self.assertEqual(await sf.refresh(p, client, probe=True), "Mains")
        self.assertEqual(client.get_tank_status.await_count, 2)
        client.get_machine_mode.return_value = sf.MachineMode.STANDBY
        self.assertIsNone(await sf.refresh(p, client, probe=True))
        self.assertIsNone(p.target)
        self.assertIsNone(p.coffee)
        self.assertIsNone(p.steam)
        self.assertEqual(client.get_plumbed_in.await_count, 3)

    async def test_initial_boiler_read_respects_live_values_and_disabled_boilers(self):
        p = sf.Panel()
        client = AsyncMock()
        client.get_machine_mode.return_value = sf.MachineMode.BREWING_MODE

        async def read_with_live_update():
            p.telemetry(BluetoothMachineTelemetry(coffee_boiler_temperature=92.5))
            return [
                BluetoothBoilerDetails(id=sf.BoilerType.COFFEE, target=93, current=90, is_enabled=True),
                BluetoothBoilerDetails(id=sf.BoilerType.STEAM, target=128, current=120, is_enabled=False),
            ]

        client.get_boilers.side_effect = read_with_live_update
        await sf.refresh(p, client)
        self.assertEqual((p.coffee, p.steam, p.target), (92.5, None, 93))
        p.telemetry(BluetoothMachineTelemetry(steam_boiler_temperature=118))
        self.assertEqual(p.steam, 118)

    async def test_slow_poll_cannot_override_live_events(self):
        p = sf.Panel()
        client = AsyncMock()

        async def slow_read():
            p.shot(BluetoothBrewingData(started_dose_index="1").derive_state())
            return sf.MachineMode.STANDBY

        async def slow_boilers():
            p.set_mode(sf.MachineMode.STANDBY)
            return [BluetoothBoilerDetails(id=sf.BoilerType.COFFEE, target=93, current=94, is_enabled=True)]

        client.get_machine_mode.side_effect = slow_read
        await sf.refresh(p, client)
        self.assertIsNotNone(p.start)
        p.finish()
        client.get_machine_mode.side_effect = None
        client.get_machine_mode.return_value = sf.MachineMode.BREWING_MODE
        client.get_boilers.side_effect = slow_boilers
        self.assertIsNone(await sf.refresh(p, client, probe=True))
        self.assertIsNone(p.target)
        self.assertIsNone(p.coffee)
        client.get_plumbed_in.assert_not_awaited()

    async def test_probe_rejects_failed_status_and_preserves_auth_message(self):
        panel = sf.Panel()
        config = dict(address="demo", token="fake")
        client = AsyncMock()
        client.shot_counter_active = True
        client.start_shot_counter.return_value = True
        client.disconnect.side_effect = lambda: panel.connection(False)
        with patch.object(sf, "select_device", AsyncMock()), patch.object(sf, "Client", return_value=client):
            client.get_machine_mode.side_effect = TimeoutError()
            self.assertFalse(await sf.monitor(panel, config, probe=True))
            client.get_machine_mode.side_effect = None
            client.get_machine_mode.return_value = sf.MachineMode.BREWING_MODE
            client.get_boilers.side_effect = sf.BluetoothAuthenticationFailed()
            self.assertFalse(await sf.monitor(panel, config, probe=True))
        self.assertEqual(panel.link, "Pair again")
        self.assertEqual(client.disconnect.await_count, 2)

    async def test_subscription(self):
        p = sf.Panel()
        config = dict(address="demo",token="fake")
        client = AsyncMock()
        client.shot_counter_active = True
        client.get_machine_mode.return_value = sf.MachineMode.STANDBY
        with patch.object(sf,"select_device",AsyncMock()), patch.object(sf,"Client",return_value=client):
            for supported in (True,False):
                client.start_shot_counter.return_value = supported
                self.assertEqual(await sf.monitor(p,config,probe=True),supported)
        self.assertEqual(client.disconnect.await_count,2)
        self.assertEqual(p.link,"No shot counter")

    async def test_event_stream(self):
        p = sf.Panel()
        req = make_mocked_request("GET","/events")
        route = await sf.app_for(p).router.resolve(req)
        with patch.object(sf.web,"StreamResponse") as ctor:
            stream = ctor.return_value = AsyncMock()
            stream.write.side_effect = ConnectionResetError
            await route.handler(req)
            message = stream.write.call_args.args[0].decode()
            self.assertEqual(json.loads(message.removeprefix("data: ")),p.snapshot())
            self.assertFalse(p.listeners)
