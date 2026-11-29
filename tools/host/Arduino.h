// Host stand-in for the few Arduino and FreeRTOS calls evr.h uses (tools/evr_test.cpp).
#pragma once
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdarg>
#include <string>
#include <vector>
extern uint32_t fakeMs;
static inline uint32_t millis() { return fakeMs; }
typedef void *SemaphoreHandle_t;
#define portMAX_DELAY 0
static inline SemaphoreHandle_t xSemaphoreCreateMutex() { return (void *)1; }
static inline void xSemaphoreTake(SemaphoreHandle_t, int) {}
static inline void xSemaphoreGive(SemaphoreHandle_t) {}
extern std::vector<std::string> serialLines;
struct FakeSerial {
  void printf(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
    char b[300]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); serialLines.push_back(b);
  }
};
extern FakeSerial Serial;
