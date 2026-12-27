// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      Arduino.h
//      Purpose :   What the video processor's firmware uses of Arduino's library
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

//
//      Its time is the Agon's own, not that of the computer it is running on.
//
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>
#include <limits.h>
#include <cmath>
#include <algorithm>
#include "vdp_platform.h"

#define debug_log(...)          ((void)0)

using std::min;
using std::max;
using std::abs;

#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
#ifdef _WIN32
typedef unsigned int uint;
#endif
#define INPUT                   (1)
#define OUTPUT                  (2)
#define LOW                     (0)
#define HIGH                    (1)

typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef void *TaskHandle_t;
#define pdPASS                  (1)
#define pdMS_TO_TICKS(ms)       ((TickType_t)(ms))

static inline uint32_t millis(void) { return VDPMilliseconds(); }
static inline TickType_t xTaskGetTickCountFromISR(void) { VDPService();return VDPMilliseconds(); }
static inline TickType_t xTaskGetTickCount(void) { return xTaskGetTickCountFromISR(); }
static inline void delay(uint32_t ms) { const uint32_t start = VDPMilliseconds();while (VDPMilliseconds() - start < ms) VDPWait(); }
static inline void vTaskDelay(TickType_t ms) { delay(ms); }
static inline void delayMicroseconds(uint32_t us) { }
static inline BaseType_t xTaskCreatePinnedToCore(void (*f)(void *),const char *n,uint32_t s,void *a,int p,TaskHandle_t *t,int c) { return pdPASS; } // (See vdp.cpp)
static inline int xPortGetCoreID(void) { return 0; }

static inline void *ps_malloc(size_t size) { return VDPAllocate(size); }
static inline void *PreferPSRAMAlloc(size_t size) { return VDPAllocate(size); }
static inline long map(long v,long from1,long from2,long to1,long to2) { return (from2 == from1) ? to1 : (v - from1) * (to2 - to1) / (from2 - from1) + to1; }
#define DEG_TO_RAD              (0.017453292519943295)

struct CoreUsage { static int busiestCore(void) { return 0; } };
enum { ESP_RST_POWERON,ESP_RST_SW };
static inline int esp_reset_reason(void) { return ESP_RST_POWERON; }
static inline void esp_restart(void) { VDPAskForReset(); }
