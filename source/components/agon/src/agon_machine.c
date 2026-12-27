// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_machine.c
//      Purpose :   The Agon Light : its memory, and running it
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      0 to 1FFFF is the processor's own flash memory, with MOS in it, and 40000 to BFFFF is RAM. The processor has another 8K, which
//      MOS puts over the end of that. It shares nothing with the video processor (../../vdp) but a serial link.
//
//      Time goes in slices of 1200 cycles, which is about 7 bytes of that link, and stops for anything that interrupts.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "agon_module.h"
#include "agon_local.h"
#include "vdp_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#include "esp_attr.h"
#endif
#ifdef CPU_DEBUGGER
#include "ez80_debugger.h"
#define EXECUTE         DBGExecute
#else
#define EXECUTE         EZ80Execute
#endif

uint8_t *mchMemory = NULL;
static uint8_t *chip = NULL;                                                        // The processor's own 8K
static int64_t clock = 0;                                                           // Cycles, at the start of what is being run
static bool isRunning = false,isTurbo = false;
static int times = 1,owed = 0;                                                      // Turbo : its cycles in one of the time's
static int blankIn = 0,blankFor = 0;                                                // Of the picture : 1/15360 of a second each
static char started[FS_MAXFILENAMESIZE + 1] = "";

// *******************************************************************************************
//
//                                         Its memory
//
// *******************************************************************************************

//
//      The processor's own 8K can be at the end of any 64K. If it is in the first 1M then it is in mchMemory, and what is under it is
//      kept. Otherwise it is where nothing else is. Either way what is read below 1M needn't be asked about, nor what is written to
//      RAM, and the instructions only when there is a jump : there is room before and after "chip" for one that leaves it.
//
#define EDGE                (256)
#define NOWHERE             (16)

static uint8_t *under = NULL;                                                       // What it is over
static uint8_t nowhere[NOWHERE];                                                    // FF : a jump to 38
static uint32_t chipFrom = 0xFFE000;

static uint8_t _ReadOther(uint32_t a);
static void _WriteOther(uint32_t a,uint8_t d);
static const uint8_t *_CodeOther(uint32_t a);
static void _MoveChip(uint32_t to);

#ifndef RUNTIME
#define EZ80_CODE           IRAM_ATTR
#endif
#define EZ80_BEGIN          uint8_t * const memory = mchMemory;
#define EZ80_READ(a)        (__builtin_expect((a) < MCH_MEMORY,1) ? memory[(a)] : _ReadOther(a))
#define EZ80_WRITE(a,d)     { const uint32_t _to = (a);if (__builtin_expect(_to - MCH_RAM < MCH_RAM_SIZE,1)) memory[_to] = (d); else _WriteOther(_to,(d)); }
#define EZ80_CODE_AT(a)     (__builtin_expect((a) < MCH_MEMORY,1) ? memory : _CodeOther(a))
#define EZ80_READS_AT(a)    (__builtin_expect((a) < MCH_MEMORY - 3,1) ? memory + (a) : NULL)
#define EZ80_WRITES_AT(a)   (__builtin_expect((a) - MCH_RAM < MCH_RAM_SIZE - 3,1) ? memory + (a) : NULL)
#define EZ80_IN(p)          PRTRead(p)
#define EZ80_OUT(p,d)       { PRTWrite((p),(d));_MoveChip(prtChipOn ? (prtChipPage << 16) | 0xE000 : 0x1000000); }
#include "ez80_execute.h"

static bool _IsChip(uint32_t a) { return a - chipFrom < MCH_CHIP_SIZE; }
static uint8_t __attribute__((noinline)) KEEPINRAM(_ReadOther)(uint32_t a) { return _IsChip(a) ? chip[a - chipFrom] : 0xFF; }
static void __attribute__((noinline)) KEEPINRAM(_WriteOther)(uint32_t a,uint8_t d) {
    if (_IsChip(a)) { if (a < MCH_MEMORY) mchMemory[a] = d; else chip[a - chipFrom] = d; }
}
static const uint8_t * __attribute__((noinline)) KEEPINRAM(_CodeOther)(uint32_t a) {
    return (a >= MCH_MEMORY && a - chipFrom + EDGE / 2 < MCH_CHIP_SIZE + EDGE) ? chip - chipFrom : nowhere - a;
}

static void __attribute__((noinline)) _MoveChip(uint32_t to) {
    if (to == chipFrom) return;
    if (chipFrom < MCH_MEMORY) {
        memcpy(chip,mchMemory + chipFrom,MCH_CHIP_SIZE);
        memcpy(mchMemory + chipFrom,under,MCH_CHIP_SIZE);
    }
    chipFrom = to;
    if (chipFrom < MCH_MEMORY) {
        memcpy(under,mchMemory + chipFrom,MCH_CHIP_SIZE);
        memcpy(mchMemory + chipFrom,chip,MCH_CHIP_SIZE);
    }
}

uint8_t MCHPeek(uint32_t a) { a &= 0xFFFFFF;return (a >= MCH_MEMORY) ? _ReadOther(a) : mchMemory[a]; }
void MCHPoke(uint32_t a,uint8_t d) { a &= 0xFFFFFF;if (a - MCH_RAM < MCH_RAM_SIZE) mchMemory[a] = d; else _WriteOther(a,d); }

#ifdef CPU_DEBUGGER
static void _DebuggerLines(int n,char *buffer) {                                    // At most 17 characters, or 9 for 1 to 3
    int w,h,c;
    VDPGetSize(&w,&h,&c);
    switch (n) {
        case 0: sprintf(buffer,"VDU\t%dx%d %d",w,h,c);break;
        case 1: sprintf(buffer,"PTB\t%02X",PRTPeek(0x9A));break;
        case 2: sprintf(buffer,"PTC\t%02X",PRTPeek(0x9E));break;
        case 3: sprintf(buffer,"PTD\t%02X",PRTPeek(0xA2));break;
        case 4: sprintf(buffer,"UA\t%02X %02X",PRTPeek(0xC1),PRTPeek(0xC5));break;
        case 5: sprintf(buffer,"T0\t%02X%02X %02X",PRTPeek(0x82),PRTPeek(0x81),PRTPeek(0x80));break;
        case 6: sprintf(buffer,"T1\t%02X%02X %02X",PRTPeek(0x85),PRTPeek(0x84),PRTPeek(0x83));break;
    }
}
#endif

// *******************************************************************************************
//
//                                          Running it
//
// *******************************************************************************************

void *VDPAllocate(size_t size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
}

bool MCHInitialise(void) {
    mchMemory = VDPAllocate(MCH_MEMORY);under = VDPAllocate(MCH_CHIP_SIZE);
    #ifdef RUNTIME
    chip = malloc(MCH_CHIP_SIZE + 2 * EDGE);
    #else
    chip = heap_caps_malloc(MCH_CHIP_SIZE + 2 * EDGE,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    #endif
    if (mchMemory == NULL || under == NULL || chip == NULL || !VIDInitialise() || !VDPInitialise()) return false;
    memset(chip,0xFF,MCH_CHIP_SIZE + 2 * EDGE);chip += EDGE;
    memset(nowhere,0xFF,NOWHERE);
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MCHPeek,_DebuggerLines,MCHReset);
    #endif
    return true;
}

void MCHReset(void) {
    chipFrom = 0xFFE000;
    memset(mchMemory,0xFF,MCH_MEMORY);memset(mchMemory + MCH_RAM,0,MCH_RAM_SIZE);memset(chip,0,MCH_CHIP_SIZE);
    ROMLoad(mchMemory);
    owed = 0;blankIn = blankFor = 0;
    VDPReset();
    PRTReset();
    EZ80Reset();
    VIDRedraw();
    #ifdef CPU_DEBUGGER
    DBGAfterReset();
    #endif
}

/**
 * @brief      The programs in a card's "mos" folder are loaded at B0000, not 40000. They begin with a jump to there.
 */
static bool _IsForMOS(const char *path) {
    uint8_t start[4] = { 0 };
    const int32_t h = FSOpenMode((char *)path,FSMODE_READ);
    if (h < 0) return false;
    FSRead(h,start,4);FSClose(h);
    return start[0] == 0xC3 && start[3] == 0x0B;
}

/**
 * @brief      MOS does what a file called !boot.obey says when it starts. For this, it is given one.
 */
bool MCHStart(const char *name) {
    char text[2 * FS_MAXFILENAMESIZE + 64],folder[FS_MAXFILENAMESIZE + 1],path[FS_MAXFILENAMESIZE + 1];
    FSOBJECTINFO o;
    snprintf(path,sizeof(path),"%s",name);
    if (path[0] == '\0') { started[0] = '\0';FILSetFirst(NULL);MCHReset();return true; }
    if (!STGIsAvailable() || FSStatus(path,&o) < 0 || o.isDirectory) return false;
    const char *type = strrchr(path,'.');
    if (type != NULL && strcasecmp(type,".img") == 0) {
        if (!CRDInsert(path)) return false;
        started[0] = '\0';FILSetFirst(NULL);MCHReset();
        return true;
    }
    const int size = strlen(FILFolder());
    if (strncasecmp(path,FILFolder(),size) != 0 || (size != 0 && path[size] != '/')) {
        const char *home = HOME "/card";
        const int n = strlen(home);
        if (strncasecmp(path,home,n) == 0 && path[n] == '/') FILSetAll(false); else FILSetAll(true); // It isn't in the folder : then all of it is.
    }
    if (CRDWhere()[0] != '\0') CRDInsert("");
    snprintf(folder,sizeof(folder),"%s",path + strlen(FILFolder()));
    char *file = strrchr(folder,'/');
    if (file == NULL) return false;
    *file++ = '\0';
    const char *in = folder[0] ? folder : "/";
    const bool isBASIC = type != NULL && (strcasecmp(type,".bas") == 0 || strcasecmp(type,".bbc") == 0);
    if (isBASIC) FILAddBASIC();
    if (isBASIC) snprintf(text,sizeof(text),"cd \"%s\"\r\nbbcbasic %s\r\n",in,file);
    else if (type != NULL && (strcasecmp(type,".txt") == 0 || strcasecmp(type,".obey") == 0)) snprintf(text,sizeof(text),"cd \"%s\"\r\nexec \"%s\"\r\n",in,file);
    else {
        const char *at = _IsForMOS(path) ? " &B0000" : "";
        snprintf(text,sizeof(text),"cd \"%s\"\r\nload \"%s\"%s\r\nrun%s\r\n",in,file,at,at);
    }
    snprintf(started,sizeof(started),"%s",path);
    FILSetFirst(text);
    MCHReset();
    return true;
}

const char *MCHStarted(void) { return started; }
const char *MCHMissing(void) { return ""; }

int64_t MCHClock(void) { return clock; }
int64_t MCHNow(void) { return isRunning ? clock + EZ80_CYCLES() / times : clock; }
void MCHSetTurbo(int on) { isTurbo = on != 0;if (!isTurbo) { times = 1;owed = 0; } }
int MCHGetTurbo(void) { return isTurbo; }

/**
 * @brief      More, if a frame took less time than there is, or less.
 */
void MCHAdjustTurbo(int taken,int most) {
    if (!isTurbo) return;
    const int was = times;
    if (taken > most && times > 1) times -= (taken > most * 5 / 4 && times > 2) ? 2 : 1;
    else if (times < MCH_MOST_TIMES && taken * (times + 2) / (times + 1) < most) times++;
    if (times != was) owed = 0;
}

/**
 * @brief      Run the processor to a time. It may go a few cycles past, and then has less to do the next time.
 */
static void KEEPINRAM(_RunTo)(int64_t until) {
    while (clock < until) {
        const int64_t to = PRTNext(clock,until);
        owed += (int)(to - clock) * times;
        while (owed > 0) {
            isRunning = true;
            const int run = EXECUTE(owed);
            isRunning = false;
            owed -= run;MCHGetStatistics()->cycles += run;
            if (run == 0 && !COMAppRunning()) owed = 0;                             // (The debugger, as it is being closed)
        }
        clock = to;
        PRTUpdate(clock);
    }
}

/**
 * @brief      Run a frame.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(MCHRunFrame)(bool draw) {
    PADUpdate();
    for (int i = 0;i < MCH_SLICES;i++) {
        VDPRunTo(clock * 125 / (MCH_CLOCK / 8000));
        blankIn += VDPGetRate();
        if (blankFor > 0 && --blankFor == 0) PRTVerticalSync(false);
        if (blankIn >= MCH_FRAMES * MCH_SLICES) {
            blankIn -= MCH_FRAMES * MCH_SLICES;blankFor = 8;
            VDPVerticalSync();PRTVerticalSync(true);
            #ifdef CPU_DEBUGGER
            DBGNewFrame();
            #endif
        }
        PRTUpdate(clock);
        _RunTo(clock + MCH_SLICE);
    }
    if (draw) VIDDraw();
}
