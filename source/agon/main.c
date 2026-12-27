// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      main.c
//      Purpose :   AGON emulator
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Options, on the PC :
//
//          -start <file>       A program on the storage (.bin, .bas or .bbc), or a card's image (.img)
//          -card <file>        An image, and don't start anything
//          -allstorage         The card is all of the storage, and not only its folder
//          -turbo              The processor as fast as there is time for
//          -speed <n>          Run at n times the speed, 1-16 ; 0 is flat out
//          -frames <n>         Run for n frames, then close
//          -press <buttons>    Hold gamepads' buttons from given frames : see input.c
//          -screenshot <file>  Save the display (a PPM file on the PC) when it closes
//          -dump <file>        Save the first 1M of its memory when it closes
//          -type <text>        Press the keys that type it, when it has started
//          -samples <file>     Save the sound : 16 bits, two channels, 48000Hz
//          -debug              Start stopped, in the debugger (Scroll Lock)
//

#include "agon.h"
#include "agon_module.h"
#include "control_module.h"
#include "network_module.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "ez80_debugger.h"
#endif
#include <string.h>
#include <strings.h>
#include <stdlib.h>

#define FLAT_OUT_US     (14000)
#define REPORT_FRAMES   (500)
#define TYPE_FRAME      (150)                                                       // -type starts here

static int speed = -1;
static FILE *samples = NULL;                                                        // -samples
static uint32_t framesWanted = 0;
static const char *pictureFile = NULL,*dumpFile = NULL;
static const char *startFile = NULL,*typed = NULL;

static void _Options(void) {
    for (int i = 0;i < COMArgumentCount();i++) {
        const char *option = COMArgument(i),*value = COMArgument(i + 1);
        #ifdef CPU_DEBUGGER
        if (strcmp(option,"-debug") == 0) DBGStartStopped();
        #endif
        if (strcmp(option,"-allstorage") == 0) FILSetAll(true);
        if (strcmp(option,"-turbo") == 0) MCHSetTurbo(true);
        if (value == NULL) continue;
        if (strcmp(option,"-speed") == 0) speed = atoi(value);
        if (strcmp(option,"-frames") == 0) framesWanted = atoi(value);
        if (strcmp(option,"-screenshot") == 0) pictureFile = value;
        if (strcmp(option,"-dump") == 0) dumpFile = value;
        if (strcmp(option,"-type") == 0) typed = value;
        if (strcmp(option,"-press") == 0 && !INPSetPresses(value)) LOG("-press %s makes no sense",value);
        if (strcmp(option,"-card") == 0 && !CRDInsert(value)) LOG("There is no card %s",value);
        if (strcmp(option,"-start") == 0) startFile = value;
        if (strcmp(option,"-samples") == 0) samples = fopen(value,"wb");
    }
}

/**
 * @brief      -type : \n is RETURN.
 */
static void _Type(void) {
    char text[512];
    int size = 0;
    for (;*typed != '\0' && size < (int)sizeof(text) - 1;typed++) {
        if (typed[0] == '\\' && typed[1] == 'n') { text[size++] = '\n';typed++; } else text[size++] = *typed;
    }
    text[size] = '\0';typed = NULL;
    KEYType(text);
}

static bool _SavePicture(void) {
    FILE *f = fopen(pictureFile,"wb");
    if (f == NULL) { LOG("Can't write %s",pictureFile);return false; }
    VIDRedraw();MCHRunFrame(true);VIDFlush();
    fprintf(f,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    const uint8_t *p = DSPGetFrameBuffer();
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++,p += 3) { fputc(p[2],f);fputc(p[1],f);fputc(p[0],f); }
    return fclose(f) == 0;
}

static bool _SaveMemory(void) {
    FILE *f = fopen(dumpFile,"wb");
    if (f == NULL) { LOG("Can't write %s",dumpFile);return false; }
    for (int a = 0;a < MCH_MEMORY;a++) fputc(MCHPeek(a),f);
    return fclose(f) == 0;
}

static void _SaveSamples(void) {                                                    // -samples : a frame's
    static int16_t buffer[2 * 2048];
    for (int count = 1;count > 0;) { count = AUDTake(buffer,2048);fwrite(buffer,4,count,samples); }
}

int MAINPROGRAM(void) {
    STGInitialise();
    DSPInitialise();
    HIDInitialise();
    SNDInitialise();
    NETInitialise();
    if (!MCHInitialise()) { LOG("Not enough memory");return 1; }
    const bool hasSound = AUDInitialise(SNDGetSampleFrequency());
    INPInitialise();
    #ifdef CPU_DEBUGGER
    DBGSetIdle(CTLUpdate);
    #endif
    SETSetVolume(SETGetVolume());
    SETLoad();
    _Options();
    if (hasSound && samples == NULL) SNDSetSource(AUDFill);
    if (startFile == NULL) MCHReset();
    else if (!MCHStart(startFile)) { LOG("%s can't be started",startFile);if (framesWanted != 0) return 1;MCHReset(); }
    if (speed >= 0) MCHSetSpeed(speed);
    LOG("AGON started");
    MCHSTATISTICS *s = MCHGetStatistics(),last = *s;
    while (COMAppRunning()) {
        const uint64_t from = COMClockMicroseconds();
        bool enough = false;
        CTLUpdate();
        if (CTLHasNewProgram()) MENClose();
        if (MENUpdate()) { COMUpdate();continue; }
        INPUpdate();
        while (MCHUpdate()) {
            INPFrame(s->frames);
            if (typed != NULL && s->frames >= TYPE_FRAME) _Type();
            if (samples != NULL) _SaveSamples();
            enough = framesWanted != 0 && s->frames >= framesWanted;
            if (s->frames % REPORT_FRAMES == 0 && framesWanted == 0) {
                LOG("%d%% busy, %d of %d drawn, %dus out of step",
                    (int)((s->busy - last.busy) * 100 / ((uint64_t)REPORT_FRAMES * MCH_FRAME_US)),
                    (int)(s->drawn - last.drawn),REPORT_FRAMES,s->outOfStep);
                last = *s;
            }
            if (enough || MCHGetSpeed() != 0 || COMClockMicroseconds() - from >= FLAT_OUT_US) break;
        }
        if (enough) break;
        COMUpdate();
    }
    if (samples != NULL) fclose(samples);
    if (pictureFile != NULL && !_SavePicture()) return 1;
    if (dumpFile != NULL && !_SaveMemory()) return 1;
    return 0;
}
