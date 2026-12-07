// messages.cpp - see messages.h.

#include "messages.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "time_sync.h"

namespace messages {

void eventText(const Event& e, char* buffer, size_t size) {
  char when[40];
  time_sync::format(e.uptimeMs, when, sizeof(when));

  switch (e.type) {
    case EventType::Startup:
      snprintf(buffer, size,
               "Earthquake detector started.\nTime: %s\n"
               "Calibration done, electricity and water lines are ON.",
               when);
      break;
    case EventType::Alarm:
      snprintf(buffer, size,
               "EARTHQUAKE DETECTED!\nTime: %s\n"
               "Peak horizontal acceleration: %.3f g\n"
               "Lines cut off: ELECTRICITY and WATER.\n"
               "Press the reset button on the device to restore.",
               when, e.peakG);
      break;
    case EventType::Reset:
      snprintf(buffer, size,
               "System reset by button.\nTime: %s\n"
               "Recalibrated, electricity and water lines are ON again.",
               when);
      break;
  }
}

void status(char* buffer, size_t size) {
  const Snapshot s = shared::readSnapshot();
  char now[40];
  time_sync::format(millis(), now, sizeof(now));
  snprintf(buffer, size,
           "Status: %s\nTime: %s\nLines: %s\nSensor: %s\n"
           "Horizontal: %.3f g, STA/LTA: %.1f\nMQTT: %s\nUptime: %lu s",
           stateName(s.state), now, s.linesSupplied ? "ON" : "CUT OFF",
           s.sensorOk ? "OK" : "ERROR", s.horizontalG, s.ratio,
           shared::mqttConnected() ? "connected" : "offline",
           static_cast<unsigned long>(millis() / 1000));
}

void eventJson(const Event& e, char* buffer, size_t size) {
  JsonDocument doc;
  doc["type"] = eventName(e.type);
  doc["uptime_ms"] = e.uptimeMs;
  const time_t ts = time_sync::toEpoch(e.uptimeMs);
  if (ts != 0) {
    doc["ts"] = static_cast<long long>(ts);  // Unix time; omitted if unknown
  }
  if (e.type == EventType::Alarm) {
    doc["peak_g"] = e.peakG;
    doc["lines"] = "cut";
  } else {
    doc["lines"] = "on";
  }
  serializeJson(doc, buffer, size);
}

void telemetryJson(const Snapshot& s, const IntervalStats& stats, int rssi,
                   char* buffer, size_t size) {
  JsonDocument doc;
  doc["uptime_ms"] = millis();
  const time_t ts = time_sync::toEpoch(millis());
  if (ts != 0) {
    doc["ts"] = static_cast<long long>(ts);
  }
  doc["state"] = stateName(s.state);
  doc["peak_h"] = stats.peakH;  // over the last telemetry interval
  doc["rms_h"] = stats.rmsH;
  doc["peak_z"] = stats.peakZ;
  doc["sta"] = s.sta;
  doc["lta"] = s.lta;
  doc["ratio"] = s.ratio;         // at the moment of publishing
  doc["ratio_max"] = stats.maxRatio;  // highest during the interval
  doc["lines_on"] = s.linesSupplied;
  doc["sensor_ok"] = s.sensorOk;
  doc["warm"] = s.warmedUp;
  doc["rssi"] = rssi;
  serializeJson(doc, buffer, size);
}

}  // namespace messages
