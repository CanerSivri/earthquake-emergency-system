// main.cpp - entry point of the earthquake detector firmware.
//
// Skeleton only: the real modules (sensor, detection, actuators, display,
// network) are added in later steps.

#include <Arduino.h>

#include "pins.h"

void setup() {
  Serial.begin(115200);
  Serial.println();
  Serial.println("Earthquake detector: skeleton firmware started");
}

void loop() {
  delay(1000);
}
