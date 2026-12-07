# Earthquake Detection IoT Device

Term project for CMPE4638 "Introduction to Internet of Things" ("Close the Loop").

An ESP32 reads lateral acceleration from an MPU6050, detects earthquakes with an
STA/LTA algorithm, cuts off the (simulated) electricity and water lines through a
relay module, raises a local alarm and sends Telegram notifications. Sensor data is
published over MQTT/TLS to our own Python application, which stores it, checks a
rule and acts automatically.

## Pipeline

```
MPU6050 -> ESP32 (detection + cutoff) -> MQTT over TLS (EMQX Cloud Serverless) -> app/ (SQLite + rule) -> action
                                      \-> Telegram (HTTPS)
```

## Hardware

_TODO: parts list, wiring diagram and pin table (see `include/pins.h`)._

## Repository layout

| Path | Content |
|------|---------|
| `src/` | ESP32 firmware (Arduino framework) |
| `include/` | Headers: `pins.h`, `secrets.example.h` |
| `lib/` | Project libraries (e.g. the detection algorithm) |
| `test/` | Unit tests run on the computer (`pio test -e native`) |
| `app/` | Python application (MQTT subscriber, storage, rule, action) |

## Setup

### Firmware
1. Install PlatformIO (VS Code extension).
2. Copy `include/secrets.example.h` to `include/secrets.h` and fill in your values.
3. Build: `pio run` — Upload: `pio run -t upload` — Monitor: `pio device monitor`

### Application
Requires Python 3.9+.

```bash
cd app
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
cp .env.example .env        # then fill in your own values
.venv/bin/python app.py     # subscribe, store, check rules, act (Ctrl+C to stop)
```

Other scripts (run from `app/`):

| Command | Purpose |
|---------|---------|
| `.venv/bin/python fake_device.py` | Simulates the ESP32 (noise, tremors, earthquake, reset, offline) to test the server side without hardware |
| `.venv/bin/python show_db.py` | Prints what is stored in the database and which actions were taken |
| `.venv/bin/python -m unittest test_rules -v` | Offline tests of the rules |

**Rules** (checked every second on the stored data, see `app/rules.py`):
1. *Repeated shaking*: STA/LTA ≥ 2.5 in at least 3 telemetry messages within 60 s →
   Telegram alert + `{"cmd": "server_warning"}` on `<prefix>/cmd` (the device shows
   "SERVER WARNING"). At most once per 5 minutes.
2. *Device offline*: Last Will `offline` received or no telemetry for 30 s →
   Telegram alert (and a second one when the device is back online).

### MQTT topics

| Topic | Direction | Content |
|-------|-----------|---------|
| `<prefix>/telemetry` | device → app | 1 Hz JSON: state, peak/RMS horizontal acceleration, peak Z, STA, LTA, ratio, ratio_max, lines_on, rssi |
| `<prefix>/event` | device → app | `startup`, `alarm` (with `peak_g`), `reset` |
| `<prefix>/status` | device → app | `online` / `offline` (retained, Last Will) |
| `<prefix>/cmd` | app → device | `{"cmd": "server_warning"}` |

## Detection algorithm

_TODO: calibration, STA/LTA and the sustained-trigger rule._

## Security

- Own MQTT username/password (no default login), TLS on port 8883
- Telegram Bot API over HTTPS with certificate verification
- Secrets only in `include/secrets.h` and `app/.env`, both excluded by `.gitignore`

## Demo

_TODO: demo steps and backup video link._
