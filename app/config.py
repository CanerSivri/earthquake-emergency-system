"""config.py - loads all settings from app/.env.

Secrets (MQTT login, Telegram token) live only in app/.env, which is
git-ignored. Rule thresholds have sensible defaults and can be overridden in
.env without changing code.
"""

from __future__ import annotations

import os
import sys
from dataclasses import dataclass
from pathlib import Path

from dotenv import load_dotenv

APP_DIR = Path(__file__).resolve().parent
REPO_DIR = APP_DIR.parent
# Public root CA of the EMQX Cloud Serverless broker (DigiCert Global Root G2)
CA_FILE = REPO_DIR / "certs" / "emqxsl-ca.crt"

REQUIRED = [
    "MQTT_HOST", "MQTT_PORT", "MQTT_USERNAME", "MQTT_PASSWORD",
    "MQTT_TOPIC_PREFIX", "TELEGRAM_BOT_TOKEN", "TELEGRAM_CHAT_ID",
]


@dataclass(frozen=True)
class Config:
    mqtt_host: str
    mqtt_port: int
    mqtt_username: str
    mqtt_password: str
    topic_prefix: str
    telegram_token: str
    telegram_chat_id: str
    db_path: Path
    # Rule 1: repeated shaking (STA/LTA above warn_ratio in at least
    # warn_count telemetry messages within window_s seconds)
    warn_ratio: float
    warn_count: int
    window_s: int
    cooldown_s: int
    # Rule 2: device offline (no telemetry for offline_after_s seconds)
    offline_after_s: int
    # Rule 3: sensor lost; at most one "lost" message per sensor_cooldown_s
    sensor_cooldown_s: int = 60
    # Rule 1: a reading counts only if its STA (g) also reached min_sta_g
    min_sta_g: float = 0.02

    # Topic names, identical to src/config.h on the device
    @property
    def topic_telemetry(self) -> str:
        return f"{self.topic_prefix}/telemetry"

    @property
    def topic_event(self) -> str:
        return f"{self.topic_prefix}/event"

    @property
    def topic_status(self) -> str:
        return f"{self.topic_prefix}/status"

    @property
    def topic_cmd(self) -> str:
        return f"{self.topic_prefix}/cmd"


def load_config() -> Config:
    load_dotenv(APP_DIR / ".env")
    missing = [name for name in REQUIRED if not os.getenv(name)]
    if missing:
        # Only the variable names are printed, never values
        sys.exit(f"Missing in app/.env: {', '.join(missing)} (see app/.env.example)")
    if not CA_FILE.exists():
        sys.exit(f"CA certificate not found: {CA_FILE}")

    prefix = os.environ["MQTT_TOPIC_PREFIX"].rstrip("/")
    if "#" in prefix or "+" in prefix:
        sys.exit("MQTT_TOPIC_PREFIX must not contain MQTT wildcards (# or +)")

    db_path = Path(os.getenv("DB_PATH", "data/quake.db"))
    if not db_path.is_absolute():
        db_path = APP_DIR / db_path

    return Config(
        mqtt_host=os.environ["MQTT_HOST"],
        mqtt_port=int(os.environ["MQTT_PORT"]),
        mqtt_username=os.environ["MQTT_USERNAME"],
        mqtt_password=os.environ["MQTT_PASSWORD"],
        topic_prefix=prefix,
        telegram_token=os.environ["TELEGRAM_BOT_TOKEN"],
        telegram_chat_id=os.environ["TELEGRAM_CHAT_ID"],
        db_path=db_path,
        warn_ratio=float(os.getenv("RULE_WARN_RATIO", "2.5")),
        warn_count=int(os.getenv("RULE_WARN_COUNT", "3")),
        window_s=int(os.getenv("RULE_WINDOW_S", "60")),
        cooldown_s=int(os.getenv("RULE_COOLDOWN_S", "300")),
        offline_after_s=int(os.getenv("RULE_OFFLINE_AFTER_S", "30")),
        sensor_cooldown_s=int(os.getenv("RULE_SENSOR_COOLDOWN_S", "60")),
        min_sta_g=float(os.getenv("RULE_MIN_STA_G", "0.02")),
    )
