// actuators.h - relays (electricity + water lines), status LEDs and buzzer.
//
// Relay wiring (fail-safe): each line LED is connected through the relay's
// normally-open (NO) contact. Relay energized = contact closed = LED ON = line
// supplied. If the ESP32 loses power or resets, the relays drop out and both
// lines are cut, which is the safe state after an earthquake.
//
// The buzzer is an active 5 V buzzer switched by an NPN transistor, so the
// GPIO only drives the transistor base (through 1 kohm), not the buzzer itself.

#pragma once

#include <stdint.h>

namespace actuators {

// Set all pins to output with the safe idle level: lines cut, LEDs off,
// buzzer off. Call first thing in setup().
void begin();

// true = both lines supplied (relays energized), false = both cut off.
void setLinesSupplied(bool supplied);
bool linesSupplied();

void setGreen(bool on);
void setYellow(bool on);
void setRed(bool on);

// Alarm sound: call setAlarmSound(true) to start the beep pattern and keep
// calling updateBuzzer(nowMs) regularly; it switches the buzzer on and off.
void setAlarmSound(bool on);
void updateBuzzer(uint32_t nowMs);

}  // namespace actuators
