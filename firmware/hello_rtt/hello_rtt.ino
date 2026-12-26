// Step 1 bench check: blink the LED and print a counter over SEGGER RTT.
#include <SEGGER_RTT.h>

volatile unsigned tick = 0;

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  SEGGER_RTT_Init();
  SEGGER_RTT_WriteString(0, "hello from Arduino Due\n");
}

void loop() {
  digitalWrite(LED_BUILTIN, tick & 1);
  SEGGER_RTT_printf(0, "tick %u\n", tick);
  tick++;
  delay(500);
}
