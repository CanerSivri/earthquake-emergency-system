"""rules.py - checks the rules on the STORED data (the SQLite database).

Rule 1 "repeated_shaking"
    At least RULE_WARN_COUNT telemetry messages within the last RULE_WINDOW_S
    seconds had a STA/LTA ratio >= RULE_WARN_RATIO and a STA >= RULE_MIN_STA_G
    (defaults: 3 messages in 60 s with ratio >= 2.5 and STA >= 0.02 g). The
    device alarm needs the ratio >= 3 for 2 s without a break; this rule
    catches repeated shorter tremors that the device alone ignores. Fires at
    most once per RULE_COOLDOWN_S (5 min).
    Why the STA condition: in a quiet room a small bump against the desk
    already gives a high ratio (seen in the soak test: ratio 3.7 with STA
    0.004-0.012 g), so the ratio alone fired the rule. The STA is a snapshot
    at the time of the message, so very short hits between messages do not
    count; repeated tremors strong enough to matter last longer than that.

Rule 2 "device_offline" / "device_online"
    The device is offline when its Last Will "offline" arrived on the status
    topic, or when no telemetry came for RULE_OFFLINE_AFTER_S seconds (30 s).
    Fires once when it goes offline, and once when it comes back.

Rule 3 "sensor_lost" / "sensor_back"
    The latest telemetry reports sensor_ok = false: the device runs, but the
    MPU6050 does not answer (loose wire), so it cannot detect anything.
    Fires once per lost period, and once when the sensor is back. If the
    sensor flickers (lost, back, lost ...), a new "lost" message is sent at
    most once per RULE_SENSOR_COOLDOWN_S (60 s).

check_rules() only decides; actions.py carries out what it returns.
"""

from __future__ import annotations

from dataclasses import dataclass

from config import Config
from storage import Storage


@dataclass
class Finding:
    rule: str           # rule name, stored in the "actions" table
    message: str        # human-readable text for Telegram and the log
    send_command: bool  # also publish a command to the device's cmd topic


def check_rules(store: Storage, cfg: Config, now: float) -> list[Finding]:
    findings = []
    finding = _repeated_shaking(store, cfg, now)
    if finding:
        findings.append(finding)
    finding = _device_offline(store, cfg, now)
    if finding:
        findings.append(finding)
    finding = _sensor_lost(store, cfg, now)
    if finding:
        findings.append(finding)
    return findings


def _repeated_shaking(store: Storage, cfg: Config, now: float) -> Finding | None:
    count = store.count_high_ratio(since=now - cfg.window_s, min_ratio=cfg.warn_ratio,
                                   min_sta=cfg.min_sta_g)
    if count < cfg.warn_count:
        return None
    last = store.last_action_time("repeated_shaking")
    if last is not None and now - last < cfg.cooldown_s:
        return None  # already warned recently
    return Finding(
        rule="repeated_shaking",
        message=(f"Repeated shaking: STA/LTA >= {cfg.warn_ratio} and STA >= "
                 f"{cfg.min_sta_g} g in {count} readings within the last "
                 f"{cfg.window_s} s. Possible foreshocks."),
        send_command=True,
    )


def _device_offline(store: Storage, cfg: Config, now: float) -> Finding | None:
    last_seen = store.last_telemetry_time()
    status = store.last_status(cfg.topic_status)
    if last_seen is None and status is None:
        return None  # never heard of the device yet

    will_received = status is not None and status[0] == "offline"
    silent = last_seen is None or now - last_seen > cfg.offline_after_s
    offline = will_received or silent

    # Have we already reported the current offline period?
    last_off = store.last_action_time("device_offline")
    last_on = store.last_action_time("device_online")
    reported = last_off is not None and (last_on is None or last_on < last_off)

    if offline and not reported:
        reason = "it sent its Last Will 'offline'" if will_received else \
                 f"no telemetry for more than {cfg.offline_after_s} s"
        return Finding("device_offline", f"Device OFFLINE: {reason}.", send_command=False)
    if not offline and reported:
        return Finding("device_online", "Device is back ONLINE.", send_command=False)
    return None


def _sensor_lost(store: Storage, cfg: Config, now: float) -> Finding | None:
    sensor_ok = store.last_sensor_ok(cfg.topic_telemetry)
    if sensor_ok is None:
        return None  # no telemetry yet

    # Have we already reported the current "lost" period?
    last_lost = store.last_action_time("sensor_lost")
    last_back = store.last_action_time("sensor_back")
    reported = last_lost is not None and (last_back is None or last_back < last_lost)

    if not sensor_ok and not reported:
        if last_lost is not None and now - last_lost < cfg.sensor_cooldown_s:
            return None  # flickering sensor: wait for the cooldown
        return Finding("sensor_lost",
                       "Sensor lost: the device reports that the MPU6050 does not "
                       "answer. Earthquake detection is not possible until it is back.",
                       send_command=False)
    if sensor_ok and reported:
        return Finding("sensor_back", "Sensor back: the MPU6050 answers again.",
                       send_command=False)
    return None
