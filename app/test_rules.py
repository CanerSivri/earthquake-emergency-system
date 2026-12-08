"""test_rules.py - offline tests of the rules on a temporary database.
Run: python -m unittest test_rules -v   (no broker or Telegram needed)"""

from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

from config import Config
from rules import check_rules
from storage import Storage

PREFIX = "cmpe4638/test/quake"
CFG = Config(
    mqtt_host="unused", mqtt_port=8883, mqtt_username="u", mqtt_password="p",
    topic_prefix=PREFIX, telegram_token="t", telegram_chat_id="1",
    db_path=Path("unused"), warn_ratio=2.5, warn_count=3, window_s=60,
    cooldown_s=300, offline_after_s=30,
)
T0 = 1_800_000_000.0  # fixed "now" so the tests do not depend on the clock


class RuleTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.store = Storage(Path(self.tmp.name) / "test.db")

    def tearDown(self):
        self.store.db.close()
        self.tmp.cleanup()

    def telemetry(self, at: float, ratio_max: float) -> None:
        payload = json.dumps({"state": "NORMAL", "ratio": 1.0, "ratio_max": ratio_max})
        self.store.store_message(f"{PREFIX}/telemetry", payload, at)

    def telemetry_sensor(self, at: float, sensor_ok: bool) -> None:
        payload = json.dumps({"state": "NORMAL", "ratio": 1.0, "ratio_max": 1.0,
                              "sensor_ok": sensor_ok})
        self.store.store_message(f"{PREFIX}/telemetry", payload, at)

    def rules_at(self, now: float) -> list[str]:
        """Run the rules and log each finding as an action (like app.py)."""
        names = []
        for f in check_rules(self.store, CFG, now):
            self.store.db.execute(
                "INSERT INTO actions (created_at, rule, message) VALUES (?, ?, ?)",
                (now, f.rule, f.message))
            names.append(f.rule)
        return names

    def test_normal_noise_fires_nothing(self):
        for i in range(60):
            self.telemetry(T0 + i, 1.2)
        self.assertEqual(self.rules_at(T0 + 60), [])

    def test_two_tremors_are_not_enough(self):
        for i in range(60):
            self.telemetry(T0 + i, 3.0 if i in (10, 20) else 1.1)
        self.assertEqual(self.rules_at(T0 + 60), [])

    def test_three_tremors_in_window_fire_once(self):
        for i in range(60):
            self.telemetry(T0 + i, 3.0 if i in (10, 20, 30) else 1.1)
        self.assertEqual(self.rules_at(T0 + 59), ["repeated_shaking"])
        # Still true one second later, but the cooldown prevents a repeat
        self.telemetry(T0 + 60, 3.0)
        self.assertEqual(self.rules_at(T0 + 60), [])

    def test_tremors_spread_over_more_than_window_do_not_fire(self):
        for i in (0, 40, 80):
            self.telemetry(T0 + i, 3.0)
        self.assertEqual(self.rules_at(T0 + 80), [])

    def test_silence_fires_offline_then_online(self):
        self.telemetry(T0, 1.0)
        self.assertEqual(self.rules_at(T0 + 10), [])
        self.assertEqual(self.rules_at(T0 + 31), ["device_offline"])
        self.assertEqual(self.rules_at(T0 + 40), [])  # reported only once
        self.telemetry(T0 + 50, 1.0)
        self.assertEqual(self.rules_at(T0 + 50), ["device_online"])

    def test_last_will_fires_offline_immediately(self):
        self.telemetry(T0, 1.0)
        self.store.store_message(f"{PREFIX}/status", "offline", T0 + 1)
        self.assertEqual(self.rules_at(T0 + 2), ["device_offline"])

    def test_sensor_lost_fires_once_then_back(self):
        self.telemetry_sensor(T0, True)
        self.assertEqual(self.rules_at(T0), [])
        # Sensor lost: one message, not repeated every second
        for i in range(1, 11):
            self.telemetry_sensor(T0 + i, False)
            expected = ["sensor_lost"] if i == 1 else []
            self.assertEqual(self.rules_at(T0 + i), expected)
        # Sensor back: one message
        self.telemetry_sensor(T0 + 11, True)
        self.assertEqual(self.rules_at(T0 + 11), ["sensor_back"])
        self.telemetry_sensor(T0 + 12, True)
        self.assertEqual(self.rules_at(T0 + 12), [])

    def test_flickering_sensor_respects_cooldown(self):
        self.telemetry_sensor(T0, False)
        self.assertEqual(self.rules_at(T0), ["sensor_lost"])
        self.telemetry_sensor(T0 + 5, True)
        self.assertEqual(self.rules_at(T0 + 5), ["sensor_back"])
        # Lost again 10 s after the first message: inside the 60 s cooldown
        self.telemetry_sensor(T0 + 10, False)
        self.assertEqual(self.rules_at(T0 + 10), [])
        # Still lost after the cooldown: now it is reported
        self.telemetry_sensor(T0 + 61, False)
        self.assertEqual(self.rules_at(T0 + 61), ["sensor_lost"])

    def test_telemetry_without_sensor_field_counts_as_ok(self):
        self.telemetry(T0, 1.0)  # old payload format, no sensor_ok
        self.assertEqual(self.rules_at(T0), [])

    def test_no_device_ever_seen_fires_nothing(self):
        self.assertEqual(self.rules_at(T0), [])


if __name__ == "__main__":
    unittest.main()
