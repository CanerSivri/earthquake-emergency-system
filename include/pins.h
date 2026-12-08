// pins.h - every GPIO number used by the device, in one place.
//
// FINAL pin assignment, wired and verified on the hardware (2026-12-07/08,
// hardware test program in src/hwtest/ and the main firmware). The exact
// breadboard holes are in docs/wiring.md. The pins avoid the problem pins of
// the ESP32-DevKitC V4:
//   - GPIO 0, 2, 5, 12, 15 are strapping pins (affect boot mode)
//   - GPIO 6..11 are wired to the module's internal flash
//   - GPIO 34..39 are input-only and have no internal pull-up resistors
// If a pin ever changes, update this file and docs/wiring.md together.

#pragma once

// Two separate I2C buses (the ESP32 has two I2C controllers):
//  - bus 0 (Wire)  : MPU6050 only, read 100 times per second by the safety task
//  - bus 1 (Wire1) : SSD1306 OLED only, refreshed by the display code
// Sending one full OLED frame takes ~25 ms; on a shared bus that would delay
// sensor readings. With separate buses the sensor never waits for the display.
constexpr int PIN_I2C_SDA = 21;       // MPU6050 SDA (ESP32 default I2C pins)
constexpr int PIN_I2C_SCL = 22;       // MPU6050 SCL
constexpr int PIN_OLED_SDA = 33;      // OLED SDA
constexpr int PIN_OLED_SCL = 25;      // OLED SCL

// Relay module inputs (IN1 / IN2)
constexpr int PIN_RELAY_ELECTRICITY = 26;  // channel 1: electricity line
constexpr int PIN_RELAY_WATER       = 27;  // channel 2: water valve line

// The HW-383 relay board switches ON when its input is pulled LOW
// (confirmed on the real board on 2026-12-07).
constexpr bool RELAY_ACTIVE_LOW = true;

// Status LEDs, driven directly by GPIO through 220 ohm resistors
constexpr int PIN_LED_GREEN  = 16;  // normal operation
constexpr int PIN_LED_YELLOW = 17;  // warning / Wi-Fi down
constexpr int PIN_LED_RED    = 18;  // earthquake alarm

// Base of the NPN transistor that switches the 5V active buzzer (via 1 kohm)
constexpr int PIN_BUZZER = 19;

// Manual reset button: wired between the pin and GND, internal pull-up enabled,
// so the pin reads LOW while the button is pressed
constexpr int PIN_RESET_BUTTON = 32;
