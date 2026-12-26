// Heartbeat on the Due's on-board LED.
// HeartbeatLed.h, HeartbeatLed.cpp and LICENSE are copied from
// https://github.com/ThomasGravekamp/Arduino-Heartbeat-LED (commit 83dcaa2).
// This sketch follows the example in that project's README.
#include "HeartbeatLed.h"

HeartbeatLed heartbeat(LED_BUILTIN);

void setup() {
}

void loop() {
  heartbeat.update();
}
