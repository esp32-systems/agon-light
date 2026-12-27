// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      esp_heap_caps.h
//      Purpose :   ESP-IDF's memory, on a PC
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdlib.h>
#include <stdint.h>
#define MALLOC_CAP_INTERNAL     (1)
#define MALLOC_CAP_8BIT         (2)
#define MALLOC_CAP_32BIT        (4)
#define MALLOC_CAP_SPIRAM       (8)
#define MALLOC_CAP_DEFAULT      (16)
static inline void *heap_caps_malloc(size_t size,uint32_t caps) { return malloc(size); }
static inline void *heap_caps_calloc(size_t n,size_t size,uint32_t caps) { return calloc(n,size); }
static inline void *heap_caps_realloc(void *p,size_t size,uint32_t caps) { return realloc(p,size); }
static inline void heap_caps_free(void *p) { free(p); }
static inline size_t heap_caps_get_free_size(uint32_t caps) { return 4 * 1024 * 1024; }
static inline size_t heap_caps_get_allocated_size(void *p) { return 0; }
