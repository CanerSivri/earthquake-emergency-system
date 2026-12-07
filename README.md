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
_TODO: Python setup and run instructions._

## Detection algorithm

_TODO: calibration, STA/LTA and the sustained-trigger rule._

## Security

- Own MQTT username/password (no default login), TLS on port 8883
- Telegram Bot API over HTTPS with certificate verification
- Secrets only in `include/secrets.h` and `app/.env`, both excluded by `.gitignore`

## Demo

_TODO: demo steps and backup video link._
