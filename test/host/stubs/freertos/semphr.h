/* Host-test stub for freertos/semphr.h: single-threaded, tracks the lock depth. */
#pragma once
#include "freertos/FreeRTOS.h"

typedef int* SemaphoreHandle_t;
extern int stub_mutex_depth;
static inline SemaphoreHandle_t xSemaphoreCreateMutex(void) {
  return &stub_mutex_depth;
}
static inline int xSemaphoreTake(SemaphoreHandle_t m, uint32_t t) {
  (void)t;
  (*m)++;
  return pdTRUE;
}
static inline int xSemaphoreGive(SemaphoreHandle_t m) {
  (*m)--;
  return pdTRUE;
}
