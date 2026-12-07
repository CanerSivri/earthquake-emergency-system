// actuators.cpp - see actuators.h.

#include "actuators.h"

#include <Arduino.h>

#include "config.h"
#include "pins.h"

namespace actuators {

namespace {
bool supplied = false;
bool alarmSound = false;
bool buzzerOn = false;
uint32_t buzzerToggleMs = 0;

// Pin level that energizes / releases a relay, depending on the board type
uint8_t relayLevel(bool energized) {
  if (RELAY_ACTIVE_LOW) {
    return energized ? LOW : HIGH;
  }
  return energized ? HIGH : LOW;
}

// Write the level before switching the pin to output, so the relay does not
// click on for a moment during startup
void initOutput(int pin, uint8_t level) {
  digitalWrite(pin, level);
  pinMode(pin, OUTPUT);
}
}  // namespace

void begin() {
  initOutput(PIN_RELAY_ELECTRICITY, relayLevel(false));
  initOutput(PIN_RELAY_WATER, relayLevel(false));
  initOutput(PIN_LED_GREEN, LOW);
  initOutput(PIN_LED_YELLOW, LOW);
  initOutput(PIN_LED_RED, LOW);
  initOutput(PIN_BUZZER, LOW);
  supplied = false;
}

void setLinesSupplied(bool on) {
  digitalWrite(PIN_RELAY_ELECTRICITY, relayLevel(on));
  digitalWrite(PIN_RELAY_WATER, relayLevel(on));
  supplied = on;
}

bool linesSupplied() { return supplied; }

void setGreen(bool on) { digitalWrite(PIN_LED_GREEN, on ? HIGH : LOW); }
void setYellow(bool on) { digitalWrite(PIN_LED_YELLOW, on ? HIGH : LOW); }
void setRed(bool on) { digitalWrite(PIN_LED_RED, on ? HIGH : LOW); }

void setAlarmSound(bool on) {
  if (on == alarmSound) {
    return;
  }
  alarmSound = on;
  buzzerOn = on;  // start with a beep immediately
  buzzerToggleMs = millis();
  digitalWrite(PIN_BUZZER, buzzerOn ? HIGH : LOW);
}

void updateBuzzer(uint32_t nowMs) {
  if (!alarmSound) {
    return;
  }
  const uint32_t interval = buzzerOn ? BUZZER_ON_MS : BUZZER_OFF_MS;
  if (nowMs - buzzerToggleMs >= interval) {
    buzzerOn = !buzzerOn;
    buzzerToggleMs = nowMs;
    digitalWrite(PIN_BUZZER, buzzerOn ? HIGH : LOW);
  }
}

}  // namespace actuators
