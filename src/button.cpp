// button.cpp - see button.h.

#include "button.h"

#include <Arduino.h>

#include "config.h"

Button::Button(int pin)
    : pin_(pin), stableDown_(false), lastReadingDown_(false), changedMs_(0) {}

void Button::begin() { pinMode(pin_, INPUT_PULLUP); }

bool Button::pressed(uint32_t nowMs) {
  const bool readingDown = digitalRead(pin_) == LOW;

  if (readingDown != lastReadingDown_) {
    // The raw level changed: restart the debounce timer
    lastReadingDown_ = readingDown;
    changedMs_ = nowMs;
    return false;
  }

  if (readingDown != stableDown_ && nowMs - changedMs_ >= BUTTON_DEBOUNCE_MS) {
    // The new level has been stable long enough: accept it
    stableDown_ = readingDown;
    return stableDown_;  // report only the press, not the release
  }
  return false;
}
