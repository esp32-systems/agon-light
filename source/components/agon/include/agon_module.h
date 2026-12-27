// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_module.h
//      Purpose :   The Agon Light : interface
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#ifndef RUNTIME
#include "sdkconfig.h"
#endif
#include <stdint.h>
#include <stdbool.h>
#include "ez80.h"

#define MCH_CLOCK       (18432000)                                                  // The processor's cycles a second
#define MCH_FRAMES      (60)                                                        // Of the emulator's. The Agon's depend on its mode
#define MCH_SLICES      (256)                                                       // In each
#define MCH_SLICE       (MCH_CLOCK / MCH_FRAMES / MCH_SLICES)                       // Cycles : 1200 exactly
#define MCH_FRAME_US    (1000000 / MCH_FRAMES)
#define MCH_ROM_SIZE    (0x20000)
#define MCH_RAM         (0x40000)                                                   // 512K from here
#define MCH_RAM_SIZE    (0x80000)
#define MCH_MEMORY      (0x100000)                                                  // Nothing is above this
#define MCH_CHIP_SIZE   (0x2000)                                                    // The processor's own memory, at xxE000
#define MCH_MAX_SPEED   (16)
#define MCH_MOST_TIMES  (16)                                                        // Turbo

typedef struct {
    uint64_t cycles,busy;                                                           // The processor's, and microseconds
    uint32_t frames,drawn;
    int outOfStep;                                                                  // With the display, microseconds. -1 : not kept
} MCHSTATISTICS;

//      agon_machine.c
bool MCHInitialise(void);                                                           // false if there isn't enough memory
void MCHReset(void);                                                                // Turn it off, and on
void MCHSetTurbo(int on);                                                           // The processor has all the time there is
int MCHGetTurbo(void);
void MCHAdjustTurbo(int taken,int most);                                            // After a frame, microseconds
void MCHRunFrame(bool draw);
int64_t MCHClock(void);                                                             // Cycles since it was made
int64_t MCHNow(void);                                                               // The same, in the middle of an instruction
uint8_t MCHPeek(uint32_t address);                                                  // As the processor sees it, with no effects
void MCHPoke(uint32_t address,uint8_t data);
const char *MCHMissing(void);                                                       // The ROM that isn't there, or ""
bool MCHStart(const char *name);                                                    // Restart, and run this program. "" for none
const char *MCHStarted(void);
extern uint8_t *mchMemory;                                                          // The first 1M
//      agon_ports.c
void PRTReset(void);
uint8_t PRTRead(uint8_t port);
void PRTWrite(uint8_t port,uint8_t data);
uint8_t PRTPeek(uint8_t port);                                                      // With no effects
void PRTUpdate(int64_t now);                                                        // Then the interrupt is right
int64_t PRTNext(int64_t now,int64_t until);                                         // When it is to be called again, at the latest
void PRTVerticalSync(bool on);
extern uint8_t prtChipPage;                                                         // Where the processor's own memory is, or
extern bool prtChipOn;
//      agon_rom.c
const uint8_t *ROMGetBASIC(int *size);                                             // BBC BASIC, for a card without it
bool ROMLoad(uint8_t *to);                                                          // The one on the storage, or its own
bool ROMIsPatched(void);                                                            // It uses agon_files.c, and a folder can be the card
//      agon_card.c : a card with an image in it
void CRDReset(void);
uint8_t CRDExchange(uint8_t data,bool isSelected);                                  // A byte each way
bool CRDInsert(const char *name);                                                   // On the storage. "" for none
const char *CRDWhere(void);
void CRDSave(void);
//      agon_files.c : a folder of the storage, as the card
void FILReset(void);
void FILCall(int function);                                                         // MOS's FatFs, from its ROM
void FILSetAll(int on);                                                             // All of the storage, and not only its folder
int FILGetAll(void);
const char *FILFolder(void);
void FILAddBASIC(void);                                                             // Put it on the card, if it isn't there
void FILSetFirst(const char *text);                                                 // The first file that MOS does, until another. NULL : its own
//      agon_run.c
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int times);                                                        // 0 is flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // Then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);
//      agon_input.c
enum { PAD_UP = 1,PAD_DOWN = 2,PAD_LEFT = 4,PAD_RIGHT = 8,PAD_A = 16,PAD_B = 32 };
#define PADS            (2)
void PADUpdate(void);                                                               // Once a frame : gamepads, and the mouse
uint8_t PADPort(int port);                                                          // 0 is C, 1 is D : a bit is 0 when held
void PADHold(int n,uint32_t buttons);                                               // From control.py, and -press
void PADSetArrows(int on);                                                          // The arrow keys and space are one too
int PADGetArrows(void);
void KEYChanged(uint8_t code,uint8_t modifiers,bool isDown);                        // A USB key, of the computer's
void KEYType(const char *text);                                                     // Press them, one at a time
bool KEYIsTyping(void);
void KEYSetLayout(int n);                                                           // From the next restart
int KEYGetLayout(void);
//      agon_video.c
bool VIDInitialise(void);
void VIDFlush(void);                                                                // Wait until the last picture is drawn
void VIDRedraw(void);                                                               // All of the next
bool VIDDraw(void);                                                                 // false : it is still doing the last
//      agon_sound.c
bool AUDInitialise(int sampleRate);
void AUDFill(int16_t *stereo,int frames);
int AUDTake(int16_t *stereo,int most);                                              // All there is, for -samples
