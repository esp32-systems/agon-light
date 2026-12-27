// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_board.cpp
//      Purpose :   The board's task for the video processor, on the core that the eZ80 isn't on
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#ifndef RUNTIME

#include "vdp_platform.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define CORE        (1)
#define PRIORITY    (4)
#define STACK_BYTES (16 * 1024)

static TaskHandle_t task = nullptr;
static void (*program)(void) = nullptr;

static void _Task(void *) { program(); }
bool VDPStartTask(void (*function)(void)) {
    program = function;
    return xTaskCreatePinnedToCore(_Task,"vdp",STACK_BYTES,nullptr,PRIORITY,&task,CORE) == pdPASS;
}
void VDPWakeTask(void) { xTaskNotifyGive(task); }
void VDPSleepTask(void) { ulTaskNotifyTake(pdTRUE,1); }
extern "C" bool VDPIsDrawingTask(void) { return xTaskGetCurrentTaskHandle() == task; }

#endif
