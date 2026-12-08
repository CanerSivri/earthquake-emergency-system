# System architecture

How data and decisions move through the system, from the sensor to the action.
Wiring of the device: [`wiring-diagram.svg`](wiring-diagram.svg) (block level) and
[`wiring.md`](wiring.md) (exact breadboard holes).

## System diagram

```mermaid
flowchart LR
    subgraph DEV["ESP32 device"]
        S["MPU6050<br/>100 Hz"] --> SAFE["Safety task<br/>calibration + STA/LTA"]
        SAFE --> ACT["Relays, buzzer,<br/>LEDs, OLED"]
        SAFE -- "queues<br/>(never blocks)" --> NET["Network task"]
    end

    NET -- "MQTT over TLS :8883<br/>telemetry 1 Hz, events,<br/>status (retained, Last Will)" --> BRK[("EMQX Cloud<br/>broker")]
    NET -- "HTTPS (root CA)<br/>alarm, line cut,<br/>startup, reset" --> TG["Telegram"]

    BRK -- "subscribe<br/>QoS 1" --> APP["app.py<br/>(Mac)"]
    APP --> DB[("SQLite<br/>quake.db")]
    DB --> RULES["Rules, every 1 s<br/>repeated shaking,<br/>device offline,<br/>sensor lost"]
    RULES -- "[Server] alert" --> TG
    RULES -- "cmd: server_warning<br/>QoS 1" --> BRK
    BRK -- "cmd topic" --> NET
```

Plain-text version (for a slide without Mermaid):

```
 MPU6050 ─► ESP32 safety task ─► relays / buzzer / LEDs / OLED     (local action, no network)
                 │ queues
                 ▼
           ESP32 network task ──HTTPS──► Telegram  (device messages)
                 │  ▲
     MQTT/TLS    │  │ cmd: server_warning
     8883        ▼  │
           EMQX Cloud broker
                 │  ▲
                 ▼  │
             app.py ─► SQLite (quake.db) ─► rules ─► Telegram "[Server] ..."
                                                  └► publish cmd back to the device
```

Two loops close here:

1. **Local loop (safety):** sensor → detection → relays cut the lines. It runs on
   the ESP32 alone, at 100 Hz, and never waits for Wi-Fi, MQTT or Telegram.
2. **Server loop (course pipeline):** sensor → MQTT → our app stores the data and
   checks rules → action (Telegram alert and a command published back to the
   device, which turns its yellow LED on).

## Topics

All topics are under our own prefix (`cmpe4638/<student-id>/quake/`); nothing
else on the shared broker is published or subscribed.

| Topic | Direction | Content |
|-------|-----------|---------|
| `…/telemetry` | device → app | 1 Hz JSON: state, peak/RMS horizontal acceleration, STA, LTA, ratio, ratio_max, lines_on, sensor_ok, rssi |
| `…/event` | device → app | `startup`, `alarm`, `line_cut` (one per line), `reset` |
| `…/status` | device → app | `online` / `offline`, retained; `offline` is the Last Will |
| `…/cmd` | app → device | `{"cmd": "server_warning"}` |

## Why MQTT over TLS

**MQTT instead of HTTP polling.** The device keeps one connection open and
*pushes* a message whenever there is data; with HTTP the app would have to ask
the device again and again, or the device would open a new connection (and a new
TLS handshake) for every reading. MQTT's header is only a few bytes, which suits a
1 Hz stream from a microcontroller. Publish/subscribe also decouples the two sides:
the device does not need to know the app's address, and the app can be restarted
without touching the device.

MQTT has three features we use directly:

- **Last Will:** when the device connects, it leaves a retained `offline` message
  with the broker. If the device loses power or Wi-Fi, the broker publishes it by
  itself, so the app learns about the failure without any timeout guesswork (the
  30 s "no telemetry" rule is only the backup).
- **Retained status:** the device publishes `online` as retained, so the app knows
  the current state immediately when it (re)connects.
- **QoS:** the app subscribes with QoS 1 and publishes its command with QoS 1
  (delivered at least once). The ESP32 library publishes with QoS 0, so the device
  makes its events reliable itself: an event stays in its queue until the publish
  succeeds, also across a Wi-Fi outage.

**TLS on port 8883.** The broker (EMQX Cloud Serverless) accepts only encrypted
connections. Both clients check the server certificate against the DigiCert
Global Root G2 CA embedded in the code (`src/certs.h`, `certs/emqxsl-ca.crt`);
there is no `setInsecure()`, so a fake broker would be rejected. Each side logs in
with its **own username and password** (one user for the device, one for the
app, created by us in the EMQX console; no default login). The credentials live in
`include/secrets.h` and `app/.env`, which are not in the repository.

**HTTPS for Telegram.** The Telegram Bot API only offers HTTPS, so the device and
the app use it there, also with certificate checking.
