"""show_db.py - prints what is stored in the database (handy for the demo).
Run: python show_db.py"""

from __future__ import annotations

import sqlite3
from datetime import datetime

from config import load_config


def fmt(ts: float) -> str:
    return datetime.fromtimestamp(ts).strftime("%Y-%m-%d %H:%M:%S")


def main() -> None:
    cfg = load_config()
    db = sqlite3.connect(str(cfg.db_path))

    print(f"Database: {cfg.db_path}")
    for table in ("messages", "telemetry", "actions"):
        count = db.execute(f"SELECT COUNT(*) FROM {table}").fetchone()[0]
        print(f"  {table:10s} {count} rows")

    print("\nLast 5 telemetry rows:")
    for row in db.execute("SELECT received_at, state, ratio_max, peak_h, lines_on "
                          "FROM telemetry ORDER BY id DESC LIMIT 5"):
        print(f"  {fmt(row[0])}  {row[1]:11s} ratio_max={row[2] or 0:5.2f} "
              f"peak_h={row[3] or 0:.3f}g lines={'ON' if row[4] else 'CUT'}")

    print("\nEvents and status messages:")
    for row in db.execute("SELECT received_at, topic, payload FROM messages "
                          "WHERE topic NOT LIKE '%/telemetry' ORDER BY id DESC LIMIT 10"):
        print(f"  {fmt(row[0])}  {row[1].rsplit('/', 1)[-1]:7s} {row[2]}")

    print("\nAutomatic actions:")
    for row in db.execute("SELECT created_at, rule, message, telegram_ok, command_ok "
                          "FROM actions ORDER BY id DESC LIMIT 10"):
        cmd = "" if row[4] is None else f", command {'ok' if row[4] else 'FAILED'}"
        print(f"  {fmt(row[0])}  {row[1]}: {row[2]} "
              f"(Telegram {'ok' if row[3] else 'FAILED'}{cmd})")


if __name__ == "__main__":
    main()
