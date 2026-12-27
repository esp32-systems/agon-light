// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_local.h
//      Purpose :   What the library's parts ask of each other
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "vdp_module.h"
#include "fabgl.h"

#define MAX_ON_PICTURE  (260)                                                       // Sprites, and two cursors

extern fabgl::VGABaseController *vdpNow;
extern fabgl::SoundGenerator *vdpSound;

//      vdp_picture.cpp
void VDPMakePicture(bool all);
//      vdp_scale.cpp
void VDPScaleStart(int width,int height);                                           // All of it is to be shown again
void VDPScaleRow(int y,const uint8_t *row);                                         // In the 64 colours, from the top
void VDPScaleEnd(void);
//      vdp_firmware.cpp
void VDPProgram(void);                                                              // It never returns.
void VDPForget(void);                                                               // Then this, before it is started again
void VDPSoundTick(void);                                                            // Every millisecond : its envelopes
const fabgl::FontInfo *VDPDefaultFont(void);
