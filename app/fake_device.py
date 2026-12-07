"""fake_device.py - pretends to be the ESP32 so the server side can be tested
end to end without hardware. Run (while app.py is running): python fake_device.py

It publishes the same topics and JSON fields as the firmware (src/messages.cpp),
one telemetry message per second, following this script (about 65 s):

   0-20 s  normal background noise                         state NORMAL
  21,23,25 three short tremors (STA/LTA ~3, under 2 s)     -> app rule 1 fires
  35-36 s  strong shaking starts                            state WARNING
  37 s     sustained 2 s -> earthquake alarm, lines cut     event "alarm"
  37-49 s  shaking fades, alarm stays latched               state ALARM
  50 s     reset button pressed, recalibration (2 s)        state CALIBRATING
  52 s     lines restored                                   event "reset"
  52-62 s  normal again
  end      "offline" on the status topic (like the Last Will)  -> app rule 2 fires

Use --no-offline to skip the last step.
"""

from __future__ import annotations

import argparse
import json
import random
import time

from config import load_config
from mqtt_conn import make_client

random.seed(7)  # same "random" values on every run


def noise() -> dict:
    """Telemetry of a device at rest: tiny accelerations, ratio around 1."""
    ratio = random.gauss(1.0, 0.08)
    return {"peak_h": random.gauss(0.012, 0.002), "rms_h": random.gauss(0.006, 0.001),
            "peak_z": random.gauss(0.010, 0.002), "sta": 0.006, "lta": 0.006,
            "ratio": ratio, "ratio_max": ratio + abs(random.gauss(0.15, 0.05))}


def shaking(strength_g: float, ratio: float) -> dict:
    return {"peak_h": strength_g, "rms_h": strength_g * 0.6, "peak_z": strength_g * 0.3,
            "sta": 0.006 * ratio, "lta": 0.006, "ratio": ratio * 0.9, "ratio_max": ratio}


def plan(second: int) -> tuple[str, dict, bool, str | None]:
    """Return (state, values, lines_on, event) for one second of the script."""
    if second in (21, 23, 25):
        return "WARNING", shaking(0.06, random.uniform(2.8, 3.4)), True, None
    if second in (35, 36):
        return "WARNING", shaking(0.10 + 0.02 * (second - 35), 6.0 + 3 * (second - 35)), True, None
    if second == 37:
        return "ALARM", shaking(0.152, 12.0), False, "alarm"
    if 38 <= second <= 49:
        fade = max(0.0, (45 - second) / 8)  # shaking dies out around 45 s
        values = shaking(0.012 + 0.13 * fade, 1.2 + 10 * fade)
        return "ALARM", values, False, None
    if second in (50, 51):
        values = {"peak_h": 0, "rms_h": 0, "peak_z": 0, "sta": 0.006, "lta": 0.006,
                  "ratio": 1.0, "ratio_max": 0}
        return "CALIBRATING", values, False, None
    if second == 52:
        return "NORMAL", noise(), True, "reset"
    return "NORMAL", noise(), True, None


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--no-offline", action="store_true",
                        help="do not publish 'offline' at the end")
    args = parser.parse_args()

    cfg = load_config()
    client = make_client(cfg, "fake")
    # Same Last Will as the firmware: if this script dies, the broker says "offline"
    client.will_set(cfg.topic_status, "offline", qos=1, retain=True)
    client.connect(cfg.mqtt_host, cfg.mqtt_port, keepalive=30)
    client.loop_start()
    time.sleep(1)  # let the TLS connection finish

    start = time.time()
    boot_ms = 5000  # pretend the device booted 5 s ago

    def publish(topic: str, data: dict | str, retain: bool = False) -> None:
        payload = data if isinstance(data, str) else json.dumps(data)
        client.publish(topic, payload, qos=1, retain=retain)

    publish(cfg.topic_status, "online", retain=True)
    publish(cfg.topic_event, {"type": "startup", "uptime_ms": boot_ms,
                              "ts": int(time.time()), "lines": "on"})
    print("Fake device online, running the 63 s script (Ctrl+C to stop)")

    peak_of_alarm = 0.0
    for second in range(63):
        state, values, lines_on, event = plan(second)
        uptime_ms = boot_ms + int((time.time() - start) * 1000)
        now = int(time.time())

        if event == "alarm":
            peak_of_alarm = values["peak_h"]
            publish(cfg.topic_event, {"type": "alarm", "uptime_ms": uptime_ms, "ts": now,
                                      "peak_g": round(peak_of_alarm, 3), "lines": "cut"})
        elif event == "reset":
            publish(cfg.topic_event, {"type": "reset", "uptime_ms": uptime_ms, "ts": now,
                                      "lines": "on"})

        telemetry = {"uptime_ms": uptime_ms, "ts": now, "state": state,
                     **{k: round(v, 4) for k, v in values.items()},
                     "lines_on": lines_on, "sensor_ok": True,
                     "warm": not (52 <= second < 62), "rssi": random.randint(-65, -55)}
        publish(cfg.topic_telemetry, telemetry)
        print(f"t={second:2d}s {state:11s} ratio_max={values['ratio_max']:5.2f}"
              + (f"  EVENT {event}" if event else ""))
        # Sleep until the next whole second of the script
        time.sleep(max(0.0, start + second + 1 - time.time()))

    if not args.no_offline:
        print("Publishing 'offline' (simulated Last Will)")
        publish(cfg.topic_status, "offline", retain=True)
    time.sleep(1)  # let the last QoS 1 messages go out
    client.loop_stop()
    client.disconnect()
    print("Done")


if __name__ == "__main__":
    main()
