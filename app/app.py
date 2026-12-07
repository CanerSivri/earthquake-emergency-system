"""app.py - the server-side application. Run: python app.py

  ESP32 --MQTT/TLS--> broker --> app.py: store in SQLite -> check rules -> act

How it works:
  - The MQTT client runs in a background thread (paho's loop_start). Its
    on_message callback only puts each message into a queue.
  - The main thread takes messages from the queue, stores them in SQLite and
    checks the rules once per second. Only the main thread touches the
    database, which keeps SQLite usage simple and safe.
"""

from __future__ import annotations

import json
import queue
import signal
import time
from datetime import datetime

import paho.mqtt.client as mqtt

from actions import perform
from config import load_config
from mqtt_conn import make_client
from rules import check_rules
from storage import Storage

RULE_CHECK_PERIOD_S = 1.0


def describe(topic: str, payload: str) -> str:
    """One readable log line per message."""
    kind = topic.rsplit("/", 1)[-1]
    try:
        data = json.loads(payload)
    except json.JSONDecodeError:
        return f"{kind:9s} {payload}"
    if kind == "telemetry":
        return (f"{kind:9s} {data.get('state', '?'):11s} "
                f"ratio_max={data.get('ratio_max', data.get('ratio', 0)):5.2f} "
                f"peak_h={data.get('peak_h', 0):.3f}g "
                f"lines={'ON' if data.get('lines_on') else 'CUT'}")
    if kind == "event":
        extra = f" peak={data['peak_g']:.3f}g" if "peak_g" in data else ""
        if "line" in data:
            extra += f" {data['line']} (relay channel {data.get('channel', '?')})"
        return f"{kind:9s} >>> {str(data.get('type', '?')).upper()}{extra}"
    return f"{kind:9s} {payload}"


def stop_on_sigterm(signum, frame):
    # Treat "kill" like Ctrl+C, so the MQTT connection is closed cleanly
    raise KeyboardInterrupt


def main() -> None:
    signal.signal(signal.SIGTERM, stop_on_sigterm)
    cfg = load_config()
    store = Storage(cfg.db_path)
    inbox: queue.Queue = queue.Queue()

    client = make_client(cfg, "app")

    def on_connect(client, userdata, flags, reason_code, properties):
        if reason_code.is_failure:
            print(f"MQTT connection refused: {reason_code}")
            return
        print("MQTT connected (TLS), subscribing to our topics")
        # Only our own topics, never a wildcard outside our prefix
        for topic in (cfg.topic_telemetry, cfg.topic_event, cfg.topic_status):
            client.subscribe(topic, qos=1)

    def on_disconnect(client, userdata, flags, reason_code, properties):
        if reason_code.is_failure:
            print(f"MQTT connection lost ({reason_code}), reconnecting automatically")

    def on_message(client, userdata, msg):
        inbox.put((time.time(), msg.topic, msg.payload.decode("utf-8", "replace")))

    client.on_connect = on_connect
    client.on_disconnect = on_disconnect
    client.on_message = on_message

    print(f"Database: {cfg.db_path}")
    print(f"Topics:   {cfg.topic_prefix}/(telemetry|event|status), commands -> /cmd")
    client.connect(cfg.mqtt_host, cfg.mqtt_port, keepalive=30)
    client.loop_start()

    last_check = 0.0
    try:
        while True:
            try:
                received_at, topic, payload = inbox.get(timeout=0.2)
                store.store_message(topic, payload, received_at)
                stamp = datetime.fromtimestamp(received_at).strftime("%H:%M:%S")
                print(f"{stamp} {describe(topic, payload)}")
            except queue.Empty:
                pass

            now = time.time()
            if now - last_check >= RULE_CHECK_PERIOD_S:
                last_check = now
                for finding in check_rules(store, cfg, now):
                    perform(finding, cfg, client, store)
    except KeyboardInterrupt:
        print("\nStopping")
    finally:
        client.loop_stop()
        client.disconnect()


if __name__ == "__main__":
    main()
