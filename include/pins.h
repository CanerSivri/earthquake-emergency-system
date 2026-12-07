// pins.h - every GPIO number used by the device, in one place.
//
// PLACEHOLDER VALUES: the final pin assignment is not decided yet.
// The numbers below are a sensible proposal for the ESP32-DevKitC V4 that avoid
// the problem pins:
//   - GPIO 0, 2, 5, 12, 15 are strapping pins (affect boot mode)
//   - GPIO 6..11 are wired to the module's internal flash
//   - GPIO 34..39 are input-only and have no internal pull-up resistors
// Once the circuit is wired, update this file and the "Pin assignments" line
// in CLAUDE.md together.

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

// Many relay boards switch ON when their input is pulled LOW.
// Check the real board before the hardware phase and change this if needed.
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
