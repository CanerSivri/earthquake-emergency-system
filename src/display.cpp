// display.cpp - see display.h.

#include "display.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

#include "pins.h"
#include "shared_state.h"

namespace display {

namespace {
constexpr int WIDTH = 128;
constexpr int HEIGHT = 64;
constexpr uint8_t OLED_ADDRESS = 0x3C;

// Wire1 = second I2C controller, used only by the display
Adafruit_SSD1306 oled(WIDTH, HEIGHT, &Wire1, -1);  // -1: no reset pin
bool present = false;

void drawStatusBar(const Snapshot& s) {
  // Yellow area: rows 0-15. State in size 2 (12x16 px per character).
  oled.setTextSize(2);
  oled.setCursor(0, 0);
  oled.print(s.state == SystemState::Calibrating ? "CALIB" : stateName(s.state));

  // Network flags in size 1 at the right edge, one per 8-pixel row
  oled.setTextSize(1);
  oled.setCursor(98, 0);
  oled.print(shared::wifiConnected() ? "WiFi" : "----");
  oled.setCursor(98, 8);
  oled.print(shared::mqttConnected() ? "MQTT" : "----");
}

void drawBody(const Snapshot& s, uint32_t nowMs) {
  // Blue area: rows 16-63, four lines of text size 1 (8 px high + spacing)
  oled.setTextSize(1);

  oled.setCursor(0, 20);
  oled.printf("H:%6.3fg  Z:%6.3fg", s.horizontalG, s.verticalG);

  oled.setCursor(0, 31);
  oled.printf("STA/LTA: %5.1f", s.ratio);

  oled.setCursor(0, 42);
  oled.print(s.linesSupplied ? "Power+Water: ON" : "Power+Water: CUT");

  // Last line: the most important hint for the current situation
  oled.setCursor(0, 53);
  if (!s.sensorOk) {
    oled.print("SENSOR ERROR");
  } else if (s.state == SystemState::Alarm) {
    oled.printf("Peak %.3fg Press RST", s.alarmPeakG);  // 21 chars = full width
  } else if (s.state == SystemState::Calibrating) {
    oled.print(s.calibrationRetry ? "Moved! Keep still..." : "Keep still...");
  } else if (shared::serverWarningActive(nowMs)) {
    oled.print("SERVER WARNING");
  } else if (!s.warmedUp) {
    oled.print("Warming up...");
  } else {
    oled.print("Monitoring");
  }
}
}  // namespace

bool begin() {
  Wire1.begin(PIN_OLED_SDA, PIN_OLED_SCL, 400000);
  present = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  if (present) {
    oled.setTextColor(SSD1306_WHITE);
    oled.clearDisplay();
    oled.display();
  }
  return present;
}

void update() {
  if (!present) {
    return;
  }
  const Snapshot s = shared::readSnapshot();
  oled.clearDisplay();  // clears the RAM buffer only
  drawStatusBar(s);
  drawBody(s, millis());
  oled.display();  // sends the buffer to the OLED (~25 ms over I2C)
}

}  // namespace display
