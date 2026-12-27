// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_module.h
//      Purpose :   The Agon's video processor, interface
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VDP_MOST_WIDTH  (1024)
#define VDP_MOST_HEIGHT (768)

bool VDPInitialise(void);                                                           // false if there isn't enough memory
void VDPReset(void);                                                                // As when it is turned on
void VDPRunTo(uint64_t microseconds);                                               // The time now. On the PC, it does all it can
//      The serial link
bool VDPIsReady(void);                                                              // It can be sent more
void VDPSend(uint8_t b);
int VDPReceive(void);                                                               // -1 if there is nothing
//      The picture
int VDPGetRate(void);                                                               // Frames a second
void VDPVerticalSync(void);
bool VDPIsDrawing(void);
bool VDPIsDrawingTask(void);
bool VDPDraw(bool all);                                                             // Show what has changed. false : it is busy with the last
void VDPGetSize(int *width,int *height,int *colours);
//      From the computer. The key is a USB code
void VDPKey(uint8_t code,uint8_t modifiers,bool isDown);
void VDPMouse(int dx,int dy,int dz,int buttons);
void VDPSetLayout(int n);                                                           // Its keyboard's, 0 to 17, when it is reset
bool VDPFindKey(uint8_t c,uint8_t *code,uint8_t *modifiers);                       // Which types this
const char *VDPLayoutName(int n);                                                   // NULL when there are no more
//      The sound, 16 bits
int VDPSoundRate(void);
int VDPSoundReady(void);
int VDPTakeSound(int16_t *to,int count);                                            // How many there were

#ifdef __cplusplus
}
#endif
