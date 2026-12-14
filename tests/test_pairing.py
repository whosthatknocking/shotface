"""Offline pairing tests using fictitious account and Bluetooth data."""
import io
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import AsyncMock, patch

from pylamarzocco.models import Thing

import shotface as sf


class PairingTests(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.device = SimpleNamespace(name="MICRA_MR123456", address="test-device")
        self.config = Path(self.enterContext(TemporaryDirectory(dir="."))) / "machine.json"
        self.enterContext(patch.object(sf, "CONFIG", self.config))
        self.enterContext(patch.object(sf, "select_device", return_value=self.device))
        self.client = self.enterContext(patch.object(sf, "Client", return_value=AsyncMock()))
        self.client.read_token = AsyncMock(return_value="local-key\x00")
        self.cloud = self.enterContext(patch.object(sf, "LaMarzoccoCloudClient", return_value=AsyncMock()))
        self.cloud.return_value.list_things.return_value = [
            Thing(serial_number="MR000000", ble_auth_token="other-key"),
            Thing(serial_number="mr123456", ble_auth_token="test-key"),
        ]
        self.enterContext(patch("builtins.input", return_value="test@example.invalid"))
        self.password = self.enterContext(patch.object(sf.getpass, "getpass", return_value="test-password"))
        self.tty = self.enterContext(patch("sys.stdin.isatty", return_value=True))
        self.output = self.enterContext(patch("sys.stdout", new_callable=io.StringIO))
        self.enterContext(patch.object(self.output, "isatty", return_value=True))

    async def test_account_matches_only_selected_machine(self):
        await sf.pair(self.device.address, account=True)
        self.assertEqual(self.cloud.call_args.kwargs["username"], "test@example.invalid")
        self.cloud.return_value.async_register_client.assert_awaited_once()
        self.cloud.return_value.get_thing_settings.assert_not_awaited()
        self.client.read_token.assert_not_awaited()
        self.client.assert_called_once_with(self.device, "test-key")
        self.client.return_value.get_machine_mode.assert_awaited_once()
        self.client.return_value.disconnect.assert_awaited_once()
        self.assertEqual(json.loads(self.config.read_text()),
                         {"address": self.device.address, "token": "test-key"})
        self.assertEqual(self.config.stat().st_mode & 0o777, 0o600)
        for private in ("test-password", "test-key", "example.invalid", "other-key"):
            self.assertNotIn(private, self.output.getvalue())

    async def test_separate_sign_in_username(self):
        with patch("builtins.input", return_value="  TestUser42  "):
            await sf.pair(self.device.address, account=True)
        self.assertEqual(self.cloud.call_args.kwargs["username"], "TestUser42")
        self.assertNotIn("TestUser42", self.config.read_text())
        self.assertNotIn("TestUser42", self.output.getvalue())

    async def test_unmatched_and_duplicate_machines(self):
        appropriate = Thing(serial_number="MR123456", ble_auth_token="test-key")
        for records in ([], [appropriate, appropriate]):
            self.cloud.return_value.list_things.return_value = records
            with self.assertRaises(sf.PairingError):
                await sf.pair(self.device.address, account=True)
        self.cloud.return_value.get_thing_settings.assert_not_awaited()
        self.client.assert_not_called()
        self.assertFalse(self.config.exists())

    async def test_settings_key_for_selected_machine(self):
        cloud = self.cloud.return_value
        cloud.list_things.return_value[1].ble_auth_token = " \x00 "
        cloud.get_thing_settings.return_value = Thing(serial_number="MR123456", ble_auth_token="from-settings")
        await sf.pair(self.device.address, account=True)
        cloud.get_thing_settings.assert_awaited_once_with("mr123456")
        self.client.assert_called_once_with(self.device, "from-settings")
        self.client.return_value.get_machine_mode.assert_awaited_once()
        self.assertNotIn("from-settings", self.output.getvalue())

    async def test_empty_or_mismatched_settings_preserve_existing_pairing(self):
        self.config.write_text("original")
        cloud = self.cloud.return_value
        cloud.list_things.return_value[1].ble_auth_token = None
        for serial, key, reason in (("MR123456", None, "No Bluetooth key"),
                                    ("MR000000", "other-key", "do not match")):
            cloud.get_thing_settings.return_value = Thing(serial_number=serial, ble_auth_token=key)
            with self.assertRaisesRegex(sf.PairingError, reason):
                await sf.pair(self.device.address, account=True)
        self.client.assert_not_called()
        self.assertEqual(self.config.read_text(), "original")

    async def test_settings_lookup_failure_is_distinct(self):
        cloud = self.cloud.return_value
        cloud.list_things.return_value[1].ble_auth_token = None
        cloud.get_thing_settings.side_effect = TimeoutError("sensitive")
        with self.assertRaisesRegex(sf.PairingError, "Machine settings failed") as err:
            await sf.pair(self.device.address, account=True)
        self.assertNotIn("sensitive", str(err.exception))
        self.client.assert_not_called()

    async def test_verification_failure_preserves_pairing(self):
        self.config.write_text("original")
        self.client.return_value.get_machine_mode.side_effect = sf.BluetoothAuthenticationFailed()
        with self.assertRaises(sf.PairingError):
            await sf.pair(self.device.address, account=True)
        self.client.return_value.disconnect.assert_awaited_once()
        self.assertEqual(self.config.read_text(), "original")

    async def test_sign_in_requires_private_input(self):
        self.tty.return_value = False
        with self.assertRaises(sf.PairingError):
            await sf.pair(self.device.address, account=True)
        self.password.assert_not_called()
        self.cloud.assert_not_called()

    async def test_account_errors_are_redacted(self):
        self.cloud.return_value.async_get_access_token.side_effect = sf.AuthFail("sensitive")
        with self.assertRaisesRegex(sf.PairingError, "Account sign-in was rejected") as context:
            await sf.pair(self.device.address, account=True)
        self.assertNotIn("sensitive", str(context.exception))
        self.cloud.return_value.list_things.assert_not_awaited()
        self.client.assert_not_called()

    async def test_sign_in_status_keeps_response_details_private(self):
        for code, reason in ((401, "could not authenticate"), (403, "denied access")):
            async def rejected():
                session = self.cloud.call_args.kwargs["client"]
                response = SimpleNamespace(status=code, reason="private server detail")
                await session.trace_configs[0].on_request_end.send(
                    session, None, SimpleNamespace(response=response))
                raise sf.AuthFail(response.reason)

            self.cloud.return_value.async_get_access_token.side_effect = rejected
            with self.assertRaisesRegex(sf.PairingError, f"Account sign-in failed .*HTTP {code}") as err:
                await sf.pair(self.device.address, account=True)
            self.assertIn(reason, str(err.exception))
            self.assertNotIn("private server detail", str(err.exception) + self.output.getvalue())
        self.cloud.return_value.list_things.assert_not_awaited()
        self.assertFalse(self.config.exists())

    async def test_policy_notice_is_distinct(self):
        self.cloud.return_value.async_get_access_token.side_effect = sf.PolicyAcceptanceRequired()
        with self.assertRaisesRegex(sf.PairingError, "pending policy"):
            await sf.pair(self.device.address, account=True)
        self.cloud.return_value.list_things.assert_not_awaited()

    async def test_registration_failure_is_distinct(self):
        self.cloud.return_value.async_register_client.side_effect = TimeoutError("sensitive")
        with self.assertRaisesRegex(sf.PairingError, "Client registration failed") as context:
            await sf.pair(self.device.address, account=True)
        self.assertNotIn("sensitive", str(context.exception))
        self.cloud.return_value.async_get_access_token.assert_not_awaited()
        self.client.assert_not_called()

    async def test_bluetooth_only_and_empty_response(self):
        self.client.read_token.return_value = " \x00\t\n"
        with self.assertRaisesRegex(sf.PairingError, "--account"):
            await sf.pair(self.device.address)
        self.assertFalse(self.config.exists())
        self.client.read_token.return_value = "local-key\x00"
        await sf.pair(self.device.address)
        self.assertEqual(json.loads(self.config.read_text())["token"], "local-key")
        self.password.assert_not_called()
        self.cloud.assert_not_called()

    async def test_write_failure_preserves_pairing_and_cleans_temporary_file(self):
        self.config.write_text("original")
        with patch.object(sf.os, "replace", side_effect=OSError("write failed")):
            with self.assertRaises(OSError):
                await sf.pair(self.device.address)
        self.assertEqual(self.config.read_text(), "original")
        self.assertEqual(list(self.config.parent.iterdir()), [self.config])
