// supply_lines.h - the single list of building supply lines the device can
// cut off. Each line has its own relay channel.
//
// Everything that deals with lines is built from this list: switching the
// relays (actuators.cpp), the per-line Telegram notifications and the line
// names in other messages (messages.cpp). To add a line (e.g. gas), add one
// entry here and its pin in pins.h; it then gets its own relay handling and
// its own "cut off" message automatically.

#pragma once

#include <stddef.h>

#include "pins.h"

struct SupplyLine {
  const char* name;        // shown in messages, e.g. "Electricity"
  const char* relayLabel;  // e.g. "electricity relay"
  int relayChannel;        // channel number printed on the relay board
  int pin;                 // GPIO driving that relay input
};

constexpr SupplyLine SUPPLY_LINES[] = {
    {"Electricity", "electricity relay", 1, PIN_RELAY_ELECTRICITY},
    {"Water", "water valve relay", 2, PIN_RELAY_WATER},
};

constexpr size_t SUPPLY_LINE_COUNT = sizeof(SUPPLY_LINES) / sizeof(SUPPLY_LINES[0]);
