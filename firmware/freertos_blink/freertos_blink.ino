// Two FreeRTOS tasks: one blinks the LED, one sends a counter over RTT.
#include <FreeRTOS.h>
#include <task.h>
#include <SEGGER_RTT.h>

volatile uint32_t blinks = 0;
volatile uint32_t seconds = 0;

static void blinkTask(void *) {
  for (;;) {
    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    blinks++;
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

static void reportTask(void *) {
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    seconds++;
    SEGGER_RTT_printf(0, "seconds %u, blinks %u, millis %u\n",
                      (unsigned)seconds, (unsigned)blinks, (unsigned)millis());
  }
}

// Required because configCHECK_FOR_STACK_OVERFLOW is 2.
extern "C" void vApplicationStackOverflowHook(TaskHandle_t, char *name) {
  taskDISABLE_INTERRUPTS();
  SEGGER_RTT_printf(0, "stack overflow in %s\n", name);
  for (;;) {
  }
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  SEGGER_RTT_WriteString(0, "freertos_blink starting\n");

  xTaskCreate(blinkTask, "blink", configMINIMAL_STACK_SIZE, NULL, 2, NULL);
  xTaskCreate(reportTask, "report", 256, NULL, 1, NULL);
  vTaskStartScheduler();

  // Reached only if there wasn't enough heap to start the scheduler.
  SEGGER_RTT_WriteString(0, "scheduler failed to start\n");
}

void loop() {}
