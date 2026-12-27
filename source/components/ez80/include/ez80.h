// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ez80.h      
//      Purpose :   eZ80 processor, interface
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

enum { EZ_BC,EZ_DE,EZ_HL,EZ_IX,EZ_IY,EZ_REGISTERS };

typedef struct {
    union { uint32_t l;uint8_t b[4]; } r[EZ_REGISTERS];                             // 24 bits each. b[0] is the low byte.
    uint32_t alternate[3];                                                          // BC' DE' HL'
    uint32_t spl,sps;                                                               // The long stack pointer, and the short
    uint32_t pc;                                                                    // 24 bits : with MBASE at the top in Z80 mode
    uint8_t a,f,a2,f2,i,rTop,mbase,im;
    bool adl,madl,iff1,iff2,halted;
    bool afterEI;                                                                   // One more instruction before an interrupt
    volatile uint8_t lines;                                                         // EZ_LINE_xxx
    uint8_t vector;                                                                 // With EZ_LINE_IRQ
    uint64_t totalCycles;
    uint32_t breakAddress[2];                                                       // With EZ_LINE_BREAK : stop before these
    bool breakHit;
} EZ80STATE;

extern EZ80STATE ez80;

#define EZ_LINE_IRQ     (0x01)
#define EZ_LINE_NMI     (0x02)
#define EZ_LINE_STOP    (0x04)                                                      // EZ80StopExecution()
#define EZ_LINE_BREAK   (0x08)                                                      // The debugger's

#define EZ_NOBREAK      (0xFFFFFFFF)

#define EZ_FS           (0x80)
#define EZ_FZ           (0x40)
#define EZ_FH           (0x10)
#define EZ_FP           (0x04)
#define EZ_FN           (0x02)
#define EZ_FC           (0x01)

extern uint8_t ez80Parity[256];                                                     // S, Z and P of a byte

void EZ80Reset(void);
void EZ80SetIRQ(int vector);                                                        // The highest there is, or -1
void EZ80NMI(void);
void EZ80StopExecution(void);
int EZ80Execute(int cycles);                                                        // In ez80_execute.h, so in the machine

int EZ80Disassemble(uint32_t address,bool adl,uint8_t (*read)(uint32_t),char *buffer); // Returns its length
