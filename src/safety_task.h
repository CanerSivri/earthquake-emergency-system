// safety_task.h - the safety-critical loop: sensor -> calibration ->
// detection -> cutoff, plus status LEDs, buzzer and the reset button.
//
// Runs as its own FreeRTOS task on core 1 with high priority, exactly every
// 10 ms (100 Hz). It contains no network code and never waits for it, so
// detection and cutoff work the same with or without Wi-Fi.

#pragma once

// Start the safety task. Call once from setup().
void startSafetyTask();
