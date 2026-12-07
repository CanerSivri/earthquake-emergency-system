// network_task.h - everything that needs the internet: Wi-Fi, NTP time,
// MQTT telemetry/events and Telegram notifications.
//
// Runs as a low-priority FreeRTOS task on core 0, separate from the safety
// task. Blocking calls here (TLS handshakes, HTTPS requests) can never delay
// detection or cutoff.

#pragma once

// Start the network task. Call once from setup().
void startNetworkTask();
