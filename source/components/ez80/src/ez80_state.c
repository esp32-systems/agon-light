// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ez80_state.c
//      Purpose :   eZ80 processor, state
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <string.h>
#include "ez80.h"

EZ80STATE ez80;
uint8_t ez80Parity[256];

void EZ80Reset(void) {
    const uint32_t b0 = ez80.breakAddress[0],b1 = ez80.breakAddress[1];
    const uint8_t lines = ez80.lines & EZ_LINE_BREAK;
    memset(&ez80,0,sizeof(ez80));
    ez80.breakAddress[0] = b0;ez80.breakAddress[1] = b1;ez80.lines = lines;
    for (int i = 0;i < 256;i++) ez80Parity[i] = (i & EZ_FS) | (i == 0 ? EZ_FZ : 0) | (__builtin_parity(i) ? 0 : EZ_FP);
}

void EZ80SetIRQ(int vector) {
    if (vector < 0) { __atomic_fetch_and(&ez80.lines,(uint8_t)~EZ_LINE_IRQ,__ATOMIC_RELAXED);return; }
    ez80.vector = vector;
    __atomic_fetch_or(&ez80.lines,EZ_LINE_IRQ,__ATOMIC_RELAXED);
}
void EZ80NMI(void) { __atomic_fetch_or(&ez80.lines,EZ_LINE_NMI,__ATOMIC_RELAXED); }
void EZ80StopExecution(void) { __atomic_fetch_or(&ez80.lines,EZ_LINE_STOP,__ATOMIC_RELAXED); }
