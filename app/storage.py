"""storage.py - stores every MQTT message in a SQLite database.

Tables:
  messages  : every message exactly as received (topic + raw payload)
  telemetry : the telemetry fields as columns, so rules can query them
  actions   : every automatic action the application performed

Times are Unix timestamps (seconds) taken on the server when the message
arrived ("received_at"), so they do not depend on the device clock. The
device's own timestamp is kept as "device_ts" when it sends one.
"""

from __future__ import annotations

import json
import sqlite3
import time
from pathlib import Path

SCHEMA = """
CREATE TABLE IF NOT EXISTS messages (
    id          INTEGER PRIMARY KEY,
    received_at REAL NOT NULL,
    topic       TEXT NOT NULL,
    payload     TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS telemetry (
    id          INTEGER PRIMARY KEY,
    received_at REAL NOT NULL,
    device_ts   INTEGER,
    state       TEXT,
    ratio       REAL,
    ratio_max   REAL,
    sta         REAL,
    lta         REAL,
    peak_h      REAL,
    rms_h       REAL,
    peak_z      REAL,
    lines_on    INTEGER,
    rssi        INTEGER
);
CREATE INDEX IF NOT EXISTS idx_telemetry_time ON telemetry(received_at);
CREATE TABLE IF NOT EXISTS actions (
    id          INTEGER PRIMARY KEY,
    created_at  REAL NOT NULL,
    rule        TEXT NOT NULL,
    message     TEXT NOT NULL,
    telegram_ok INTEGER,
    command_ok  INTEGER
);
"""


class Storage:
    def __init__(self, db_path: Path):
        db_path.parent.mkdir(parents=True, exist_ok=True)
        self.db = sqlite3.connect(str(db_path))
        self.db.row_factory = sqlite3.Row  # rows can be read like dicts
        self.db.executescript(SCHEMA)

    def store_message(self, topic: str, payload: str, received_at: float) -> None:
        """Store a raw message; telemetry is additionally split into columns."""
        self.db.execute(
            "INSERT INTO messages (received_at, topic, payload) VALUES (?, ?, ?)",
            (received_at, topic, payload),
        )
        if topic.endswith("/telemetry"):
            self._store_telemetry(payload, received_at)
        self.db.commit()

    def _store_telemetry(self, payload: str, received_at: float) -> None:
        try:
            data = json.loads(payload)
        except json.JSONDecodeError:
            return  # still kept in "messages"
        self.db.execute(
            """INSERT INTO telemetry (received_at, device_ts, state, ratio,
               ratio_max, sta, lta, peak_h, rms_h, peak_z, lines_on, rssi)
               VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)""",
            (
                received_at, data.get("ts"), data.get("state"), data.get("ratio"),
                # Older payloads without ratio_max fall back to ratio
                data.get("ratio_max", data.get("ratio")), data.get("sta"),
                data.get("lta"), data.get("peak_h"), data.get("rms_h"),
                data.get("peak_z"), data.get("lines_on"), data.get("rssi"),
            ),
        )

    # ---- queries used by the rules ----

    def count_high_ratio(self, since: float, min_ratio: float, min_sta: float) -> int:
        """Telemetry messages since `since` whose STA/LTA reached min_ratio
        and whose STA (g) reached min_sta."""
        row = self.db.execute(
            "SELECT COUNT(*) FROM telemetry "
            "WHERE received_at >= ? AND ratio_max >= ? AND sta >= ?",
            (since, min_ratio, min_sta),
        ).fetchone()
        return row[0]

    def last_telemetry_time(self) -> float | None:
        row = self.db.execute("SELECT MAX(received_at) FROM telemetry").fetchone()
        return row[0]

    def last_sensor_ok(self, topic: str) -> bool | None:
        """sensor_ok of the latest telemetry message (None: no telemetry yet).
        Read from the stored JSON payload, so the telemetry table needs no
        extra column. A payload without the field counts as "sensor OK"."""
        row = self.db.execute(
            "SELECT json_extract(payload, '$.sensor_ok') AS ok FROM messages "
            "WHERE topic = ? ORDER BY id DESC LIMIT 1",
            (topic,),
        ).fetchone()
        if row is None:
            return None
        return row["ok"] is None or bool(row["ok"])

    def last_status(self, topic: str) -> tuple[str, float] | None:
        """Latest payload and time on the status topic ("online"/"offline")."""
        row = self.db.execute(
            "SELECT payload, received_at FROM messages WHERE topic = ? "
            "ORDER BY id DESC LIMIT 1",
            (topic,),
        ).fetchone()
        return (row["payload"], row["received_at"]) if row else None

    def last_action_time(self, rule: str) -> float | None:
        row = self.db.execute(
            "SELECT MAX(created_at) FROM actions WHERE rule = ?", (rule,)
        ).fetchone()
        return row[0]

    def log_action(self, rule: str, message: str, telegram_ok: bool,
                   command_ok: bool | None) -> None:
        self.db.execute(
            "INSERT INTO actions (created_at, rule, message, telegram_ok, command_ok) "
            "VALUES (?, ?, ?, ?, ?)",
            (time.time(), rule, message, telegram_ok, command_ok),
        )
        self.db.commit()
