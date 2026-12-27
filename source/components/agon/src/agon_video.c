// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_video.c
//      Purpose :   The picture. The video processor draws it itself
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"
#include "display_module.h"
#include "agon_module.h"
#include "vdp_module.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

static volatile bool isAll = true;

void VIDRedraw(void) { isAll = true; }

bool VIDDraw(void) {
    const bool all = isAll;
    isAll = false;
    if (VDPDraw(all)) return true;
    if (all) isAll = true;
    return false;
}

#ifdef RUNTIME
void VIDFlush(void) { }
bool VIDInitialise(void) { return true; }
#else
void VIDFlush(void) { if (!VDPIsDrawingTask()) while (VDPIsDrawing()) vTaskDelay(1); }
bool VIDInitialise(void) { DSPSetWait(VIDFlush);return true; }
#endif
