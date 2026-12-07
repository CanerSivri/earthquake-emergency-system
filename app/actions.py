"""actions.py - performs the automatic action when a rule fires.

For every finding the application:
  1. sends a Telegram message, marked "[Server]" so it is distinguishable
     from the device's own notifications
  2. if the finding asks for it, publishes {"cmd": "server_warning"} on
     <prefix>/cmd; the device then shows "SERVER WARNING" on the OLED and
     lights the yellow LED (it can never reset an alarm or switch the lines)
  3. records what was done in the "actions" table
"""

from __future__ import annotations

import json
import urllib.error
import urllib.request

import paho.mqtt.client as mqtt

from config import Config
from rules import Finding
from storage import Storage


def send_telegram(cfg: Config, text: str) -> bool:
    """POST to the Telegram Bot API over HTTPS (certificate is verified by
    Python's default SSL settings). The URL contains the token, so it is
    never printed."""
    url = f"https://api.telegram.org/bot{cfg.telegram_token}/sendMessage"
    body = json.dumps({"chat_id": cfg.telegram_chat_id, "text": text}).encode()
    request = urllib.request.Request(
        url, data=body, headers={"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            return response.status == 200
    except urllib.error.HTTPError as err:
        print(f"  Telegram error: HTTP {err.code}")
    except urllib.error.URLError as err:
        print(f"  Telegram error: {err.reason}")
    return False


def perform(finding: Finding, cfg: Config, client: mqtt.Client, store: Storage) -> None:
    print(f"  ACTION [{finding.rule}] {finding.message}")

    telegram_ok = send_telegram(cfg, f"[Server] {finding.message}")
    print(f"    Telegram: {'sent' if telegram_ok else 'FAILED'}")

    command_ok = None
    if finding.send_command:
        payload = json.dumps({"cmd": "server_warning", "reason": finding.rule})
        info = client.publish(cfg.topic_cmd, payload, qos=1)
        command_ok = info.rc == mqtt.MQTT_ERR_SUCCESS
        print(f"    Command to device: {'published' if command_ok else 'FAILED'}")

    store.log_action(finding.rule, finding.message, telegram_ok, command_ok)
