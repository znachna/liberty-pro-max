import datetime
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import ios_personal as personal


def wired(model, udid):
    return {"hardwareProperties": {"productType": model, "udid": udid},
            "connectionProperties": {"tunnelState": "connected", "pairingState": "paired",
                                     "transportType": "wired"},
            "deviceProperties": {"developerModeStatus": "enabled"}}


class PersonalTests(unittest.TestCase):
    def test_personal_team(self):
        prefs = {"IDEProvisioningTeamByIdentifier": {"a": [
            {"teamID": "AAAAAAAAAA", "isFreeProvisioningTeam": True},
            {"teamID": "BBBBBBBBBB", "isFreeProvisioningTeam": False}]}}
        self.assertEqual(personal.select_team(prefs, None), "AAAAAAAAAA")
        with self.assertRaises(ValueError):
            personal.select_team(prefs, "BBBBBBBBBB")

    def test_safe_device_choice(self):
        phone, pad = wired("iPhone19,7", "p"), wired("iPad19,1", "a")
        self.assertEqual(personal.select_device([phone, pad], None), "a")
        other = wired("iPad16,2", "b")
        with self.assertRaises(ValueError):
            personal.select_device([pad, other], None)
        self.assertEqual(personal.select_device([pad, other], "b"), "b")
        pad["connectionProperties"]["transportType"] = "wireless"
        with self.assertRaises(ValueError):
            personal.select_device([pad, phone], None)

    def test_expiry_and_memory(self):
        key = "com.apple.developer.kernel.increased-memory-limit"
        p = {"Entitlements": {"application-identifier": "T.game", key: True},
             "ProvisionedDevices": ["a"], "ExpirationDate": datetime.datetime(2099,1,1)}
        self.assertTrue(personal.verify(p, "T", "game", "a"))
        for team, bundle, device in [("T","game","b"), ("T","other","a"), ("U","game","a")]:
            with self.assertRaises(ValueError):
                personal.verify(p, team, bundle, device)
        p["Entitlements"][key] = False
        with self.assertRaises(ValueError):
            personal.verify(p, "T", "game", "a")
        p["Entitlements"][key] = True
        p["ExpirationDate"] = datetime.datetime(2020,1,1)
        with self.assertRaises(ValueError):
            personal.verify(p, "T", "game", "a")

    def test_resume_and_radio_check(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            game, mods, state = root/"game", root/"mods", root/"state"
            (game/"pc").mkdir(parents=True)
            (game/"pc"/"audio").write_bytes(b"123")
            (game/"GTAIV.exe").write_bytes(b"exe")
            (mods/"Radio Restoration").mkdir(parents=True)
            (mods/"Radio Restoration"/"song").write_bytes(b"song")
            remote = {"game/pc/audio": 2, "game/GTAIV.exe": 3}
            personal.compare(remote, game, mods, state)
            self.assertEqual(state.read_text(), "GTAIV.exe\n")
            remote["game/pc/audio"] = 3
            with self.assertRaisesRegex(ValueError, "song"):
                personal.compare(remote, game, mods)
            remote["gtaiv/drive_c/mods/Radio Restoration/song"] = 4
            personal.compare(remote, game, mods)
            personal.compare({}, game, mods, state)
            self.assertEqual(state.read_text(), "")


if __name__ == "__main__":
    unittest.main()
