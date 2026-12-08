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

### Bill of materials

| Part | Qty | Role in the project | Notes |
|------|-----|---------------------|-------|
| ESP32-DevKitC V4 (ESP32-WROOM-32D, CP2102 USB-UART, micro-USB, 38 pins) | 1 | Main controller, Wi-Fi, FreeRTOS tasks | |
| MPU6050 accelerometer/gyroscope module (HW-123 / GY-521), I2C 0x68 | 1 | Lateral acceleration for STA/LTA detection | Header soldered by hand, powered from 3.3 V |
| 0.96" SSD1306 OLED, I2C 0x3C, 128x64, pins VCC-GND-SCL-SDA | 1 | Local status display | On its own I2C bus (`Wire1`) |
| HW-383 2-channel 5 V relay module (JQC3F-05VDC-C relays, PC817 optocouplers, active-LOW) | 1 | Simulated electricity and water cutoff | RY-VCC/VCC jumper removed: inputs on 3.3 V, coils on 5 V |
| 12 mm 5 V active buzzer | 1 | Audible alarm | |
| 2N2222A NPN transistor, TO-92 | 1 | Buzzer driver (low-side switch) | |
| 5 mm LEDs: green, yellow, red (status) + 2 blue (electricity / water line) | 5 | Status and line indicators | Blue line LEDs fed from 5 V through the relay COM-NO contact (fail-safe: relay released = LED off = line cut) |
| 220 Ω resistors, 1/4 W | 5 | LED current limiting | |
| 1 kΩ resistor, 1/4 W | 1 | Transistor base resistor | |
| 12x12 mm tactile push button | 1 | Manual reset | Internal pull-up, no resistor |
| 830-point breadboards | 2 | Prototyping | One inner rail strip removed so the ESP32 fits across both |
| Jumper wires, male-male and female-male | ~40 | Connections | |
| USB Type-C to Micro-USB data cable | 1 | Power and programming from the MacBook | |

The whole circuit runs on 5 V from USB only: no external adapter and no real
solenoid valve (the water cutoff is simulated with a relay-driven LED). The
worst-case current is about 450 mA. The exact wiring, hole by hole, is in
[`docs/wiring.md`](docs/wiring.md); the pin numbers are in `include/pins.h`.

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
1. *Repeated shaking*: STA/LTA ≥ 2.5 **and** STA ≥ 0.02 g in at least 3 telemetry
   messages within 60 s →
   Telegram alert + `{"cmd": "server_warning"}` on `<prefix>/cmd` (the device shows
   "SERVER WARNING"). At most once per 5 minutes.
2. *Device offline*: Last Will `offline` received or no telemetry for 30 s →
   Telegram alert (and a second one when the device is back online).
3. *Sensor lost*: the latest telemetry reports `sensor_ok: false` (the MPU6050
   does not answer) → one Telegram alert per lost period (at most one per 60 s
   if the sensor flickers), and one "Sensor back" message when it recovers.

### MQTT topics

| Topic | Direction | Content |
|-------|-----------|---------|
| `<prefix>/telemetry` | device → app | 1 Hz JSON: state, peak/RMS horizontal acceleration, peak Z, STA, LTA, ratio, ratio_max, lines_on, rssi |
| `<prefix>/event` | device → app | `startup`, `alarm` (with `peak_g`), `line_cut` (one per line), `reset` |
| `<prefix>/status` | device → app | `online` / `offline` (retained, Last Will) |
| `<prefix>/cmd` | app → device | `{"cmd": "server_warning"}` |

## Detection algorithm

The detector is plain C++ in `lib/detection/` (no Arduino code), so it is unit
tested on the computer (`pio test -e native`, 10 tests). On the ESP32 it runs in
the safety task at 100 Hz and never waits for Wi-Fi, MQTT or Telegram.

### Calibration

At startup (and after every reset) the device must lie still for 2 s. The mean
of each axis over these 200 samples is the offset: gravity on Z plus any small
tilt of the module. It is subtracted from every later sample. If any axis
varies by more than 0.02 g (standard deviation) the device was moved, and the
calibration starts again. While calibrating, the lines stay cut.

### Signal and averages

The detection signal is the horizontal acceleration after calibration,
`h = sqrt(ax² + ay²)`. Z (vertical, where gravity sits) is published as extra
information but is not used as the trigger: the device detects lateral shaking.

- **STA** (short-term average) ≈ the last **0.5 s** of `h`: how strong the
  shaking is right now.
- **LTA** (long-term average) ≈ the last **10 s** of `h`: the normal background
  vibration at this place.

Both are exponential moving averages (`avg += (h - avg) / N`), so no sample
buffer is needed. The first 10 s after a calibration are a warm-up without
decisions.

### Trigger conditions

An earthquake is declared only when **all** of these hold **without a break for
2 s**:

| # | Condition | Value | Why |
|---|-----------|-------|-----|
| 1 | STA / LTA | ≥ **3** | Shaking is much stronger than the usual background |
| 2 | STA | ≥ **0.05 g** | Strong in absolute terms: small changes in a quiet room do not count |
| 3 | Shake fraction | ≥ **50 %** of the last **1 s** of samples had `h` ≥ 0.05 g | Earthquakes shake continuously; knocks and footsteps are short hits with gaps |
| 4 | Duration | conditions 1-3 held for **2 s** | A single spike can never trigger |

While conditions 1-3 hold but not yet for 2 s, the state is WARNING. Any break
starts the 2 s over.

**LTA freeze rule:** while the detector is in WARNING (or ALARM), the LTA is
frozen, so the earthquake itself does not raise the "background" level and hide
its own trigger. In NORMAL the LTA always follows the signal. Freezing it
whenever the ratio was ≥ 3 (the first version) locked the ratio at ~3.7 on the
real board after the module settled at a slightly different tilt; the unit test
`test_small_lasting_offset_does_not_lock_ratio` covers this case.

### Test results on the hardware

Measured on 2026-12-08 with the module taped to the breadboard, on a desk with
a monitor fan, keyboard and mouse. Values from the 1 Hz telemetry (`peak_h` and
`ratio_max` are the highest values within each second).

| Test | peak_h | Highest STA | ratio_max | Result |
|------|--------|-------------|-----------|--------|
| Resting (45 min soak) | ~0.009 g (max 0.076 g) | 0.0037 g average | ~1.0 average | no trigger |
| Single tap on the table | 0.062 g | 0.011 g | 2.90 | no trigger |
| Hard knock (door-slam style) | 0.169 g | ≈ 0.018 g | 3.65 | no trigger (below 0.05 g) |
| Walking around the desk, 20 s | 0.054 g | 0.010 g | 2.52 | no trigger |
| Sustained shake, 5 s | 0.431 g | 0.208 g | 17.35 | **ALARM after ~3 s** |

The amplitude floor was raised from 0.03 g to 0.05 g after the first round:
with 0.03 g the hard knock (STA ≈ 0.033 g, ratio 8.3) passed conditions 1 and 2
for a moment and only the 2 s duration stopped it. With 0.05 g a knock fails two
independent checks, and a real shake (STA 0.14-0.21 g) still has a margin of
3-4×.

### Alarm and reset

On ALARM the device cuts both lines (relays released, blue LEDs off), turns on
the red LED and the buzzer, and queues the Telegram messages (earthquake +
one per cut line) and MQTT events. The alarm is **latched**: it stays even when
the shaking stops. Only the manual reset button leaves it. The device then
recalibrates (the sensor may have shifted during the quake), and only after a
successful calibration it restores the lines and sends a `reset` event.

## Security

- Own MQTT username/password (no default login), TLS on port 8883
- Telegram Bot API over HTTPS with certificate verification
- Secrets only in `include/secrets.h` and `app/.env`, both excluded by `.gitignore`

## Demo

Live demo, in this order. Before class: phone hotspot on (2.4 GHz, visible),
MPU6050 taped down, Telegram open on the phone.

1. **Start the application** on the Mac (before the device, so the app does not
   report the device offline first):
   ```bash
   cd app && .venv/bin/python app.py
   ```
   Wait for `MQTT connected (TLS), subscribing to our topics`.
2. **Power the device** (USB). Do not touch the table.
3. **Wait ~15 s**: calibration (2 s, OLED "Keep still...", yellow LED blinking),
   then warm-up (10 s, "Warming up..."). Telegram gets the startup message.
4. **Show NORMAL**: OLED status bar `NORMAL`, `WiFi`, `MQTT`, "Power+Water: ON",
   "Monitoring"; green LED on, both blue line LEDs on. The app prints one
   telemetry line per second.
5. **Single hard knock** on the table (door-slam style): the OLED values jump,
   nothing triggers. Explain: short hit, STA stays below 0.05 g and the
   conditions must hold for 2 s.
6. **Sustained shake, 5 s**: hold both breadboards and slide them side to side
   (1-2 cm, ~3 times per second). After ~1 s WARNING, after ~3 s ALARM:
   - red LED on, buzzer beeping, both blue line LEDs **off**, OLED
     "Power+Water: CUT" and the peak value
   - Telegram: "EARTHQUAKE DETECTED!", then "Electricity line cut off" and
     "Water line cut off"
   - the app prints `>>> ALARM` and two `>>> LINE_CUT` lines, then the server
     rule: "[Server] Repeated shaking ..." in Telegram; its `server_warning`
     command turns the device's yellow LED on for 30 s (the OLED keeps showing
     the alarm)

   Stop shaking: the alarm stays (latched), the lines stay cut.
7. **Press reset** and keep still: recalibration (2 s), then the blue LEDs come
   back on, green LED on, Telegram reset message, app prints `>>> RESET`.
8. **Show the stored data**:
   ```bash
   cd app && .venv/bin/python show_db.py
   ```
   Row counts, the last telemetry rows, the events and the server actions.

### If something goes wrong

- **Wi-Fi / hotspot**: the OLED shows `----` instead of `WiFi` and the yellow
  LED is on. The ESP32 only sees 2.4 GHz networks; keep the hotspot screen
  open (some phones hide it otherwise). The device retries every 10 s.
  Detection and cutoff keep working offline; Telegram messages and events are
  sent once the connection is back.
- **EMQX broker unreachable**: the OLED shows `----` instead of `MQTT`, and the
  app stops receiving telemetry (after 30 s it reports the device offline if it
  is still connected itself). Check that the deployment is running and within
  its free quota in the EMQX console. The device still detects, cuts the lines
  and sends Telegram messages, which do not go through MQTT.
- **Sensor lost**: the OLED shows "SENSOR ERROR", the yellow LED is on, and the
  app sends "[Server] Sensor lost". Usually a loose wire. Unplug USB, re-seat the
  MPU6050 and its four wires (`docs/wiring.md`, section 8), plug in again and
  keep still for 15 s.
