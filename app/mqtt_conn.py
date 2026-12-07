"""mqtt_conn.py - creates an MQTT client connected to our broker over TLS.

Shared by the application (app.py) and the fake device (fake_device.py):
- TLS on port 8883, the broker certificate is checked against
  certs/emqxsl-ca.crt (the same root CA the ESP32 uses)
- login with our own username/password from app/.env
- a unique client ID per program run, e.g. "quake-app-3f9a1c", so it never
  collides with the device ("quake-dev-...") or another running script
"""

from __future__ import annotations

import secrets
import ssl

import paho.mqtt.client as mqtt

from config import CA_FILE, Config


def make_client(cfg: Config, role: str) -> mqtt.Client:
    """role is a short name used in the client ID, e.g. "app" or "fake"."""
    client_id = f"quake-{role}-{secrets.token_hex(3)}"
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id)
    client.username_pw_set(cfg.mqtt_username, cfg.mqtt_password)
    # CERT_REQUIRED + hostname check: refuse any server that cannot prove it
    # is our broker
    client.tls_set(ca_certs=str(CA_FILE), cert_reqs=ssl.CERT_REQUIRED)
    client.reconnect_delay_set(min_delay=1, max_delay=30)
    return client
