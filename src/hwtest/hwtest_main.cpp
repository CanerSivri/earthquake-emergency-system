// hwtest_main.cpp - standalone hardware test program (PlatformIO env "hwtest").
//
// Tests every part one at a time, controlled with single key presses in the
// serial monitor (115200 baud, no Enter needed):
//   s = I2C scan on both buses      o = OLED test pattern
//   m = MPU6050: print WHO_AM_I, then raw acceleration X/Y/Z in g five times
//       per second (press m again to stop)
//   l = idle levels of the I2C lines (wiring check)
//   g / y / r = toggle green / yellow / red LED
//   b = buzzer on for 1 second
//   1 / 2 = toggle relay 1 (electricity) / relay 2 (water)
//   0 = everything off (relays released)        h = help
// Button presses and releases on GPIO 32 are printed at any time.
//
// It uses include/pins.h and the firmware's own MPU6050 driver (src/sensor.cpp),
// so it tests exactly the pins and sensor code of the real firmware.
// It is not part of the main firmware (excluded in platformio.ini).

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include "pins.h"
#include "sensor.h"

namespace {

Adafruit_SSD1306 oled(128, 64, &Wire1, -1);
bool oledReady = false;

Mpu6050 mpu(Wire);
bool mpuStreaming = false;
uint32_t mpuLastPrintMs = 0;
constexpr uint32_t MPU_PRINT_INTERVAL_MS = 200;  // 5 lines per second

bool green = false, yellow = false, red = false;
bool relay1 = false, relay2 = false;

// Button debouncing
bool buttonStable = HIGH;   // HIGH = released (internal pull-up)
bool buttonLast = HIGH;
uint32_t buttonChangedMs = 0;

// Level to write on a relay input so the relay is energized (true) or released.
int relayLevel(bool energized) {
    if (RELAY_ACTIVE_LOW) return energized ? LOW : HIGH;
    return energized ? HIGH : LOW;
}

void printHelp() {
    Serial.println();
    Serial.println("=== Hardware test ===");
    Serial.println("s = I2C scan          o = OLED pattern");
    Serial.println("m = MPU6050 WHO_AM_I + raw accel X/Y/Z in g (m again = stop)");
    Serial.println("l = I2C line levels (idle SDA/SCL)");
    Serial.println("g / y / r = toggle green / yellow / red LED");
    Serial.println("b = buzzer 1 s");
    Serial.println("1 / 2 = toggle relay 1 (electricity) / relay 2 (water)");
    Serial.println("0 = all off           h = this help");
    Serial.println("Button presses are printed automatically.");
    Serial.println();
}

void scanBus(TwoWire& bus, const char* name) {
    Serial.printf("I2C scan %s: ", name);
    int found = 0;
    for (uint8_t addr = 1; addr < 127; addr++) {
        bus.beginTransmission(addr);
        if (bus.endTransmission() == 0) {
            Serial.printf("0x%02X ", addr);
            found++;
        }
    }
    if (found == 0) Serial.print("no devices");
    Serial.println();
}

void scanAll() {
    scanBus(Wire1, "Wire1 (OLED, SDA 33 / SCL 25)");
    scanBus(Wire, "Wire  (MPU6050, SDA 21 / SCL 22)");
}

// Idle level of the I2C lines with the ESP32's weak pull-DOWN on (~45 kohm).
// A line reads HIGH only if the module's own pull-up resistors (a few kohm,
// powered from 3V3) are connected and powered.
// LOW means: module not powered, wire missing, or a line shorted to GND.
void checkLines() {
    Wire1.end();
    Wire.end();
    const int pins[] = {PIN_OLED_SDA, PIN_OLED_SCL, PIN_I2C_SDA, PIN_I2C_SCL};
    const char* names[] = {"OLED SDA", "OLED SCL", "MPU SDA ", "MPU SCL "};
    for (int i = 0; i < 4; i++) {
        pinMode(pins[i], INPUT_PULLDOWN);
        delay(2);
        Serial.printf("%s (GPIO %d): %s\n", names[i], pins[i],
                      digitalRead(pins[i]) == HIGH ? "HIGH" : "LOW");
    }
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire1.begin(PIN_OLED_SDA, PIN_OLED_SCL);
    oledReady = false;
}

// Reads the MPU6050 identity register WHO_AM_I (0x75). A genuine chip answers
// 0x68; some clones answer another value (e.g. 0x70, 0x72, 0x98) but still work.
// Returns -1 if the chip does not answer.
int readWhoAmI() {
    Wire.beginTransmission(0x68);
    Wire.write(0x75);
    if (Wire.endTransmission(false) != 0) return -1;
    if (Wire.requestFrom(static_cast<uint8_t>(0x68), static_cast<uint8_t>(1)) != 1) return -1;
    return Wire.read();
}

// Key m: start or stop printing the raw acceleration.
void toggleMpu() {
    if (mpuStreaming) {
        mpuStreaming = false;
        Serial.println("MPU6050: stopped");
        return;
    }
    int who = readWhoAmI();
    if (who < 0) {
        Serial.println("MPU6050: no answer at 0x68 on Wire (check SDA 21 / SCL 22 / 3V3)");
        return;
    }
    Serial.printf("MPU6050: WHO_AM_I = 0x%02X %s\n", who,
                  who == 0x68 ? "(genuine MPU6050)" : "(not 0x68: clone chip, usually fine)");
    if (!mpu.begin()) {
        Serial.println("MPU6050: configuration failed");
        return;
    }
    Serial.println("MPU6050: +-2 g, 100 Hz, raw values (no calibration). m = stop");
    Serial.println("Lying flat, Z up: X ~ 0, Y ~ 0, Z ~ +1.00 g");
    mpuStreaming = true;
    mpuLastPrintMs = 0;
}

// Prints one line of raw acceleration every MPU_PRINT_INTERVAL_MS.
void printMpu() {
    uint32_t now = millis();
    if (now - mpuLastPrintMs < MPU_PRINT_INTERVAL_MS) return;
    mpuLastPrintMs = now;
    Vec3 a;
    if (!mpu.read(a)) {
        Serial.println("MPU6050: read error");
        return;
    }
    Serial.printf("X %+6.3f g   Y %+6.3f g   Z %+6.3f g   horizontal %5.3f g\n",
                  a.x, a.y, a.z, sqrtf(a.x * a.x + a.y * a.y));
}

void showOledPattern() {
    if (!oledReady) {
        oledReady = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
        if (!oledReady) {
            Serial.println("OLED: begin() failed (no answer at 0x3C on Wire1)");
            return;
        }
    }
    oled.clearDisplay();
    // Top 16 rows (yellow area): filled bar with dark text
    oled.fillRect(0, 0, 128, 16, SSD1306_WHITE);
    oled.setTextColor(SSD1306_BLACK);
    oled.setTextSize(2);
    oled.setCursor(4, 1);
    oled.print("HW TEST");
    // Blue area: frame, text and a small checkerboard
    oled.setTextColor(SSD1306_WHITE);
    oled.drawRect(0, 18, 128, 46, SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setCursor(6, 24);
    oled.print("OLED 0x3C on Wire1");
    oled.setCursor(6, 36);
    oled.print("SDA 33  SCL 25");
    for (int y = 48; y < 60; y += 4) {
        for (int x = 6; x < 122; x += 4) {
            if (((x + y) / 4) % 2 == 0) oled.fillRect(x, y, 4, 4, SSD1306_WHITE);
        }
    }
    oled.display();
    Serial.println("OLED: pattern sent");
}

void setLed(int pin, bool& state, const char* name) {
    state = !state;
    digitalWrite(pin, state ? HIGH : LOW);
    Serial.printf("%s LED (GPIO %d): %s\n", name, pin, state ? "ON" : "off");
}

void setRelay(int pin, bool& state, int channel, const char* name) {
    state = !state;
    int level = relayLevel(state);
    digitalWrite(pin, level);
    Serial.printf("Relay %d %s (GPIO %d): %s, pin written %s, pin reads %s\n",
                  channel, name, pin, state ? "ENERGIZED" : "released",
                  level == LOW ? "LOW" : "HIGH",
                  digitalRead(pin) == LOW ? "LOW" : "HIGH");
}

void beep() {
    Serial.println("Buzzer (GPIO 19): ON for 1 s");
    digitalWrite(PIN_BUZZER, HIGH);
    delay(1000);
    digitalWrite(PIN_BUZZER, LOW);
    Serial.println("Buzzer: off");
}

void allOff() {
    green = yellow = red = relay1 = relay2 = false;
    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW, LOW);
    digitalWrite(PIN_LED_RED, LOW);
    digitalWrite(PIN_BUZZER, LOW);
    digitalWrite(PIN_RELAY_ELECTRICITY, relayLevel(false));
    digitalWrite(PIN_RELAY_WATER, relayLevel(false));
    Serial.println("All off: LEDs off, buzzer off, both relays released");
}

void checkButton() {
    bool level = digitalRead(PIN_RESET_BUTTON);
    uint32_t now = millis();
    if (level != buttonLast) {
        buttonLast = level;
        buttonChangedMs = now;
    }
    if (level != buttonStable && now - buttonChangedMs >= 30) {
        buttonStable = level;
        Serial.println(level == LOW ? "Button (GPIO 32): PRESSED" : "Button (GPIO 32): released");
    }
}

}  // namespace

void setup() {
    // Relays released before the pins become outputs (no click at boot)
    digitalWrite(PIN_RELAY_ELECTRICITY, relayLevel(false));
    digitalWrite(PIN_RELAY_WATER, relayLevel(false));
    pinMode(PIN_RELAY_ELECTRICITY, OUTPUT);
    pinMode(PIN_RELAY_WATER, OUTPUT);

    pinMode(PIN_LED_GREEN, OUTPUT);
    pinMode(PIN_LED_YELLOW, OUTPUT);
    pinMode(PIN_LED_RED, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);
    pinMode(PIN_RESET_BUTTON, INPUT_PULLUP);
    allOff();

    Serial.begin(115200);
    delay(300);
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire1.begin(PIN_OLED_SDA, PIN_OLED_SCL);

    printHelp();
    scanAll();
}

void loop() {
    checkButton();
    if (mpuStreaming) printMpu();

    if (Serial.available()) {
        char c = Serial.read();
        switch (c) {
            case 's': scanAll(); break;
            case 'l': checkLines(); break;
            case 'o': showOledPattern(); break;
            case 'm': toggleMpu(); break;
            case 'g': setLed(PIN_LED_GREEN, green, "Green"); break;
            case 'y': setLed(PIN_LED_YELLOW, yellow, "Yellow"); break;
            case 'r': setLed(PIN_LED_RED, red, "Red"); break;
            case 'b': beep(); break;
            case '1': setRelay(PIN_RELAY_ELECTRICITY, relay1, 1, "electricity"); break;
            case '2': setRelay(PIN_RELAY_WATER, relay2, 2, "water"); break;
            case '0': allOff(); break;
            case 'h': printHelp(); break;
            default: break;   // ignore Enter and other keys
        }
    }
    delay(5);
}
