// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_platform.h
//      Purpose :   What the library asks of what it is running on (vdp_task.cpp)
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stddef.h>

extern "C" void *VDPAllocate(size_t size);                                                  // Where there is a lot of it. free() it
uint32_t VDPMilliseconds(void);
void VDPService(void);                                                              // Call it often : the picture may be wanted
void VDPWait(void);                                                                 // Nothing to do until something changes
void VDPAskForReset(void);
int VDPTakeByte(void);                                                              // From the eZ80, or -1
int VDPPeekByte(void);
int VDPBytesWaiting(void);
void VDPGiveByte(uint8_t b);                                                        // To it

bool VDPStartTask(void (*function)(void));                                          // vdp_board.cpp : the board's task
void VDPWakeTask(void);
void VDPSleepTask(void);                                                            // Until it is woken, or a tick
