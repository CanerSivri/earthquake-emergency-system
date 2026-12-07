// display.h - 0.96" SSD1306 OLED (128x64, I2C address 0x3C, own I2C bus).
//
// Layout (the top 16 pixel rows of this module are yellow, the rest blue):
//   yellow status bar : system state in large letters + WiFi / MQTT flags
//   blue area         : live acceleration, STA/LTA ratio, line status, hints
//
// Runs from loop() at low priority; it only reads the shared snapshot, so a
// slow or missing display can never delay detection.

#pragma once

namespace display {

// Initialise the OLED. Returns false if it does not answer (system keeps
// working without a display).
bool begin();

// Redraw the screen from the current shared state.
void update();

}  // namespace display
