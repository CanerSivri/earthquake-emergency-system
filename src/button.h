// button.h - debounced push button (the manual reset button).
//
// A mechanical button "bounces": for a few milliseconds after pressing, the
// contact opens and closes many times. We only accept a new level after it
// has stayed the same for BUTTON_DEBOUNCE_MS, and report each press once.
//
// Wiring: pin -> button -> GND, internal pull-up enabled, so the pin reads
// HIGH when released and LOW when pressed.

#pragma once

#include <stdint.h>

class Button {
 public:
  explicit Button(int pin);

  void begin();

  // Call regularly. Returns true exactly once per press (on the press edge).
  bool pressed(uint32_t nowMs);

 private:
  int pin_;
  bool stableDown_;       // debounced state: true = pressed
  bool lastReadingDown_;  // raw reading from the previous call
  uint32_t changedMs_;    // when the raw reading last changed
};
