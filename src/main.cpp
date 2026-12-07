// main.cpp - entry point of the earthquake detector firmware.
//
// setup() only puts every output into a safe state and starts the parts:
//   - safety task  : sensor, detection, relays, LEDs, buzzer, button (core 1)
//   - network task : Wi-Fi, NTP, MQTT, Telegram (core 0)
//   - loop()       : refreshes the OLED display
// See shared_state.h for how they exchange data without waiting on each other.

#include <Arduino.h>

#include "actuators.h"
#include "config.h"
#include "display.h"
#include "network_task.h"
#include "safety_task.h"
#include "shared_state.h"

void setup() {
  // First: relays released (lines cut), LEDs and buzzer off
  actuators::begin();

  Serial.begin(115200);
  Serial.println();
  Serial.println("Earthquake detector starting");

  shared::begin();
  if (!display::begin()) {
    Serial.println("OLED not found, continuing without display");
  }

  startSafetyTask();
  startNetworkTask();
}

void loop() {
  display::update();
  delay(DISPLAY_PERIOD_MS);
}
