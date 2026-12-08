# Wiring

All wiring is done with **USB unplugged**. Before plugging USB back in, check
VCC/GND of every module (no 5 V wire may touch a GPIO or the 3V3 rail).

Power comes only from USB. ESP32 `5V` pin = USB 5 V, ESP32 `3V3` pin = 3.3 V from
the board's regulator.

Hole names: `A-g53` = breadboard A, column g, row 53. Both breadboards have
rows 1-63 and columns a-e | center gap | f-j. A row strip (a-e or f-j) is one
electrical node; the two halves of a row are **not** connected across the gap.

## Breadboard layout

Breadboards A (left) and B (right) are clipped together with **one** rail strip
between them (A's right rail). That middle rail lies under the ESP32 and is
**not used**: never plug anything into it.

```
  A outer rails      BREADBOARD A                    BREADBOARD B       B outer rails
  (3V3 / GND)    a b c d e | f g h i j  [middle]  a b c d e | f g h i j  (5V / GND)
                                         [ rail ]
  rows 1-44:     OLED, button,             unused   line LEDs, buzzer,
                 MPU6050 (rows 30-37)               status LEDs
  rows 45-63:              free free . ●  ┌─ESP32─┐ ▒ ▒ ▒ ● free
                                     3V3..5V    GND..CLK
                                     (col j)    (col d)
                                         └─USB at row 63, off the edge
```

- **ESP32 left header** (3V3 ... 5V) in **column j of A, rows 45-63**. Free
  holes for each left pin: **f, g, h, i** of the same row.
- **ESP32 right header** (GND ... CLK) in **column d of B, rows 45-63**.
  Columns a-c are under the ESP32 PCB, so each right pin has **only hole e**
  free: one wire per pin. Each wire from a right pin goes up to rows 1-44,
  where the parts sit.
- **A's outer (left) rails** = **3V3** (+) and **GND** (-).
  **B's outer (right) rails** = **5V** (+) and **GND** (-). Label them with tape.
- The two GND rails are bridged; the two + rails are **never** connected.
- Long breadboards often split their rails in the middle (around row 31-32).
  If the printed rail line has a gap, bridge + to + and - to - **on the same
  breadboard** with short jumpers. Every rail used here must run the full length.

### ESP32 pin rows (DevKitC V4, 38 pins)

| Row | A, col j (left header)      | B, col d (right header)             |
| --- | --------------------------- | ----------------------------------- |
| 45  | **3V3** → 3V3 rail   | **GND** → B GND rail         |
| 46  | EN                          | 23                                  |
| 47  | VP (36)                     | **22** MPU6050 SCL            |
| 48  | VN (39)                     | TX                                  |
| 49  | 34                          | RX                                  |
| 50  | 35                          | **21** MPU6050 SDA            |
| 51  | **32** reset button   | GND (unused)                        |
| 52  | **33** OLED SDA       | **19** buzzer transistor      |
| 53  | **25** OLED SCL       | **18** red LED                |
| 54  | **26** relay IN1      | 5                                   |
| 55  | **27** relay IN2      | **17** yellow LED             |
| 56  | 14                          | **16** green LED              |
| 57  | 12                          | 4                                   |
| 58  | **GND** → A GND rail | 0                                   |
| 59  | 13                          | 2                                   |
| 60  | D2                          | 15                                  |
| 61  | D3                          | D1                                  |
| 62  | CMD                         | D0                                  |
| 63  | **5V** → B 5V rail   | CLK                                 |

Pin names are printed on the ESP32 next to every pin. Before wiring, check that
row 45 really is `3V3` (A) and `GND` (B), and row 63 is `5V` (A) and `CLK` (B).

## Connections

Each line is one wire or part: "from hole → to hole". "A 3V3 rail" means any
hole of A's outer + rail; pick one near the row given.

### 1. Power

| #  | From              | To                      | Note                                                      |
| -- | ----------------- | ----------------------- | --------------------------------------------------------- |
| P1 | `A-f45` (3V3)   | A 3V3 rail, near row 45 |                                                           |
| P2 | `A-f58` (GND)   | A GND rail, near row 58 |                                                           |
| P3 | `A-i63` (5V)    | B 5V rail, near row 60  | long jumper over the ESP32; keep it clear of the USB plug |
| P4 | `B-e45` (GND)   | B GND rail, near row 45 |                                                           |
| P5 | A GND rail, row 1 | B GND rail, row 1       | GND bridge (the ESP32 also links its GND pins internally) |

### 2. OLED SSD1306 (VCC-GND-SCL-SDA, 0x3C) - breadboard A

Plug the OLED header into **column e, rows 10-13**. The header pins are straight,
so the module lies flat, screen up, with its body over the f-j side (rows ~6-17
there are empty). Its holes under the body cannot be used.

In this orientation the pins run **SDA, SCL, GND, VCC from row 10 to row 13**
(the module's printed order VCC-GND-SCL-SDA, read from the other end). Always
follow the labels printed on the module, not the row order.

| #  | OLED pin | Header hole | Wire from | Wire to                    |
| -- | -------- | ----------- | --------- | -------------------------- |
| O1 | SDA      | `A-e10`     | `A-b10`   | `A-g52` (GPIO 33)          |
| O2 | SCL      | `A-e11`     | `A-b11`   | `A-g53` (GPIO 25)          |
| O3 | GND      | `A-e12`     | `A-a12`   | A GND rail                 |
| O4 | VCC      | `A-e13`     | `A-a13`   | **A 3V3 rail** (never 5 V) |

### 3. Reset button (4-leg tact switch) - breadboard A

Place it across the center gap with its legs in `A-e20`, `A-e22`, `A-h20`,
`A-h22`. Only the **diagonal** legs `A-e20` and `A-h22` are used: a diagonal
pair is always the switch, whatever the orientation. Nothing may be plugged
into the f-j side of row 20 (the unused leg `A-h20` is there).

| #  | From                     | To                      |
| -- | ------------------------ | ----------------------- |
| B1 | `A-a20` (leg e20 side) | `A-h51` (GPIO 32)     |
| B2 | `A-j22` (leg h22 side) | A GND rail, near row 22 |

No resistor: the firmware enables the ESP32's internal pull-up.

### 4. Relay board HW-383 (off the breadboard, female-male jumpers)

**First, with USB unplugged: remove the jumper cap between RY-VCC and VCC on J1.**
Female end on the relay pin, male end in the breadboard.

| #  | Relay board pin | To                                                                 |
| -- | --------------- | ------------------------------------------------------------------ |
| R1 | J2 `VCC`      | **A 3V3 rail** (optocoupler input side only)                 |
| R2 | J2 `GND`      | A GND rail                                                         |
| R3 | J2 `IN1`      | `A-h54` (GPIO 26, electricity)                                   |
| R4 | J2 `IN2`      | `A-h55` (GPIO 27, water)                                         |
| R5 | J1 `RY-VCC`   | **B 5V rail** (relay coils)                                  |
| R6 | J1 `GND`      | B GND rail                                                         |
| R7 | J1 `VCC`      | **nothing** (it is the 3.3 V net once the jumper is removed) |

The inputs are active-LOW (`RELAY_ACTIVE_LOW = true` in `include/pins.h`):
GPIO LOW = relay energized = line supplied.

### 5. Line LEDs on the relay screw terminals - breadboard B, rows 6-18

Each relay has three screw terminals: **NO** (normally open), **COM** (common),
**NC** (normally closed). Read the printed labels; if unclear, check with a
multimeter: with the relay off, COM-NC conducts and COM-NO does not.
Clamp the male end of a jumper (or a solid wire) in the screw terminal.

The LEDs use **COM and NO**, so a released relay (power loss, reset, alarm)
means LED OFF = line cut (fail-safe). NC stays unused.

Long LED leg = anode (+), short leg / flat edge = cathode (-).

| #  | From                           | To                                                             |
| -- | ------------------------------ | -------------------------------------------------------------- |
| L1 | K1 `COM`                     | B 5V rail                                                      |
| L2 | K1 `NO`                      | `B-f6`                                                       |
| L3 | 220 Ω resistor                | `B-h6` → `B-h10`                                          |
| L4 | blue **ELECTRICITY** LED | anode `B-j10`, cathode → **B GND rail** beside row 10 |
| L5 | K2 `COM`                     | B 5V rail                                                      |
| L6 | K2 `NO`                      | `B-f14`                                                      |
| L7 | 220 Ω resistor                | `B-h14` → `B-h18`                                         |
| L8 | blue **WATER VALVE** LED | anode `B-j18`, cathode → **B GND rail** beside row 18 |

Put the LED cathodes in the **GND (-) rail**, not the 5V rail. If the leg does
not reach, use a short jumper from the same row strip to the GND rail.

### 6. Buzzer (5 V active) with 2N2222A - breadboard B, rows 26-31

2N2222A pin order **E-B-C** (flat side facing you, legs down, left to right).
Plug it into **column g**: E in `B-g26`, B in `B-g27`, C in `B-g28`.

| #  | From                                       | To                                      | Node                                                    |
| -- | ------------------------------------------ | --------------------------------------- | ------------------------------------------------------- |
| Z1 | `B-e52` (GPIO 19)                        | `B-a27`                               | GPIO 19 to row 27, a-e side                             |
| Z2 | 1 kΩ resistor                             | `B-e27` → `B-f27` (across the gap) | to the base                                             |
| Z3 | `B-j26`                                  | B GND rail                              | emitter to GND                                          |
| Z4 | buzzer **-** (short leg / unmarked)  | `B-j28`                               | collector row                                           |
| Z5 | buzzer **+** (long leg / marked "+") | `B-j31`                               |                                                         |
| Z6 | `B-f31`                                  | **B 5V rail**                     | buzzer + to 5 V (route the wire around the buzzer body) |

Most 12 mm active buzzers have legs 3 rows apart (rows 28 and 31). If yours
differs, keep - in row 28 and move + and Z6 to the row that fits (not 26 or 27).

If the buzzer is silent or very weak: unplug USB and rotate the transistor
180° in the same holes (the base stays in `B-g27`).

### 7. Status LEDs - breadboard B, rows 36-42

Each GPIO wire goes up to the a-e side of its row; the 220 Ω resistor bridges
the gap; the LED sits on the f-j side with its cathode in the GND rail.

| #  | LED              | GPIO wire                        | 220 Ω resistor        | LED anode | LED cathode              |
| -- | ---------------- | -------------------------------- | ---------------------- | --------- | ------------------------ |
| S1 | **red**    | `B-e53` (GPIO 18) → `B-a36` | `B-e36` → `B-f36` | `B-j36` | B GND rail beside row 36 |
| S2 | **yellow** | `B-e55` (GPIO 17) → `B-a39` | `B-e39` → `B-f39` | `B-j39` | B GND rail beside row 39 |
| S3 | **green**  | `B-e56` (GPIO 16) → `B-a42` | `B-e42` → `B-f42` | `B-j42` | B GND rail beside row 42 |

### 8. MPU6050 (GY-521 style, 0x68) - breadboard A, rows 30-37

Header pins in **column a, rows 30-37**, module lying flat with the chip side
up (Z axis up), its body pointing **left** over A's outer rails, so holes b-e
of rows 30-37 stay free. The rail holes under the module body cannot be used.
(It did not fit at `B-a2..a9`: no free holes for the wires there.)

In this orientation the pins run in reverse of the printed order: **VCC in
row 37** down to INT in row 30. Always follow the labels printed on the module.
**Power it from 3V3 only** (A's + rail is 3V3; B's + rail is 5 V and must not
be used here).

| #  | MPU6050 pin        | Header hole             | Wire from     | Wire to                     |
| -- | ------------------ | ----------------------- | ------------- | --------------------------- |
| M1 | VCC                | `A-a37`               | `A-e37`     | **A 3V3 rail**, near row 37 |
| M2 | GND                | `A-a36`               | `A-e36`     | A GND rail, near row 36     |
| M3 | SCL                | `A-a35`               | `A-e35`     | `B-e47` (GPIO 22)         |
| M4 | SDA                | `A-a34`               | `A-e34`     | `B-e50` (GPIO 21)         |
| -  | XDA, XCL, AD0, INT | `A-a33` ... `A-a30` | not connected | (AD0 open = address 0x68)   |

Row 51 on B is an ESP32 GND pin, right next to GPIO 21 (row 50): an SDA wire
one row off pulls SDA to GND and the chip is not found. The `l` key of the
hardware test shows this as `MPU SDA (GPIO 21): LOW`.

If A's rails are split in the middle (around row 31-32), rows 36-37 are on the
same half as the ESP32's 3V3 (row 45) and GND (row 58) wires, so no bridge is
needed for the MPU6050.

Check with the hardware test (`pio run -e hwtest -t upload`, then
`pio device monitor`): `s` must list `0x68` on Wire, `m` prints WHO_AM_I and
the raw acceleration. Our module is a clone: WHO_AM_I = `0x70` (a genuine
MPU6050 answers `0x68`); it works the same. Lying still, Z up: X and Y near
0 g, Z near +1.00 g (first reading 2026-12-08: X +0.126, Y -0.012, Z +1.006 g;
the X offset is removed by the startup calibration).

### Hole usage at the ESP32 (to check nothing is doubled)

| Row | Breadboard A (f-i)                       | Breadboard B (e)         |
| --- | ---------------------------------------- | ------------------------ |
| 45  | f: P1 3V3 rail                           | e: P4 GND rail           |
| 47  |                                          | e: M3 MPU SCL            |
| 50  |                                          | e: M4 MPU SDA            |
| 51  | h: B1 button                             | (GND, unused: keep free) |
| 52  | g: O1 OLED SDA                           | e: Z1 buzzer             |
| 53  | g: O2 OLED SCL                           | e: S1 red LED            |
| 54  | h: R3 relay IN1                          |                          |
| 55  | h: R4 relay IN2                          | e: S2 yellow LED         |
| 56  |                                          | e: S3 green LED          |
| 58  | f: P2 GND rail                           |                          |
| 63  | i: P3 5V to B 5V rail                    |                          |

## Current budget (USB)

ESP32 with Wi-Fi up to ~250 mA peaks, two relay coils ~2 × 70 mA, buzzer ~30 mA,
LEDs ~5 × 6-9 mA: about 450 mA in the worst case (alarm with Wi-Fi sending).
That is within what a Mac USB port supplies; use a short, good USB cable.

## Before plugging in USB

Tick off every item. Everything above is done with **USB unplugged**.

Relay board HW-383:

- [ ] 1. RY-VCC/VCC jumper on J1 removed (done with USB unplugged; the cap may be
  parked on a single pin so it is not lost)
- [ ] 2. J2 `VCC` → ESP32 `3V3` (A 3V3 rail; optocoupler LED side only)
- [ ] 3. J1 `RY-VCC` → ESP32 `5V`/VIN (B 5V rail; relay coils)
- [ ] 4. `GND` → ESP32 `GND` (common ground: J2 GND on A's GND rail, J1 GND on
  B's GND rail)
- [ ] 5. `IN1` → GPIO 26 (`A-h54`), `IN2` → GPIO 27 (`A-h55`)

Rest of the circuit:

- [ ] 6. OLED `VCC` and MPU6050 `VCC` on the **3V3** rail (A's outer +), not 5 V
- [ ] 7. A 220 Ω resistor in series with **every** LED (green, yellow, red,
  ELECTRICITY, WATER VALVE)
- [ ] 8. Buzzer switched through the 2N2222A (E-B-C in `B-g26/27/28`: emitter to
  GND, collector to buzzer -), with 1 kΩ between GPIO 19 and the base;
  buzzer + on 5V
- [ ] 9. No 5 V wire touches any GPIO, the 3V3 rail or J1 `VCC`
- [ ] 10. 3V3 rail and 5V rail are not connected to each other; both GND rails
  are connected (P5)
- [ ] 11. Nothing is plugged into the middle rail strip under the ESP32
- [ ] 12. If a rail is split in the middle, its two halves are bridged on the
  same breadboard (+ to +, - to -)
