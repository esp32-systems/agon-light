// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of the AGON from the PC, over the serial link.
//      Date :      24th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between its frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK AGONCONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames left to run> <frame count>
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      ZERO <file> <offset> <n>    Write zeros, as WRITE
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      REGS                        OK <af> <bc> <de> <hl> <ix> <iy> <spl> <sps> <pc> <mb> <adl>
//      SETREG <reg> <value>        AF BC DE HL IX IY SPL SPS PC MB ADL
//      TYPE <text>                 Press the keys that type it
//      TYPING                      OK <n> : 1 while it still is
//      SET <what> [<n>]            OK <n> : CARD (1 is all of the storage), ARROWS, KEYBOARD
//      PEEK <address> <n>          OK <data> : up to 4096 bytes, as the processor sees them now
//      POKE <address> <data>
//      RESET                       Turn it off and on
//      JOYSTICK <n> <bits>         Hold a gamepad's buttons, 0 or 1 : see PAD_xxx in agon_module.h
//      PROGRAM [<name>]            OK <name> : what was started, or start one (or a card's image), or - for none
//      PAUSE, RESUME               Stop and start it
//      RUN <frames>                Run that many frames, then pause
//      TURBO [<n>]                 OK <n> : 0 or 1
//      SPEED [n]                   OK <n> : times real speed, 0 flat out
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      NETWORK [<in>]              OK <state> <address> : 0 off, 1 broken, 2 no cable, 3 no address,
//                                  4 ready. <in> 0 pretends that the cable is out, 1 in
//      REPORT <type> <id> <data>   Pretend that a USB device sent this : D (its descriptor), G
//                                  (a pad), U (unplugged) or M (mouse). id is its VID and PID
//      STATS                       OK <us> <cycles> <us busy> <frames> <drawn> <free memory> <us in a frame>
//      SOUND                       OK <data> : the last 10ms played, 16 bit samples, left, right
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//

#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "control_module.h"
#include "hid_module.h"
#include "hid_module_local.h"
#include "agon_module.h"
#include "network_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define MAX_REPORT      (512)                                                       // and a USB report
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static char *command = NULL;                                                        // The line coming in
static int commandLength = 0;
static char *reply;                                                                 // The line going out
static uint8_t *data;                                                               // (These are malloced : in PSRAM on the board.)
static bool connected = false;
static uint32_t lastCommand;

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

static char *arguments[4];
static int argumentCount;

#define CTL_OWN_CTLSetWaiting
#define CTL_OWN_IsForFiles
#define CTL_NO_IsForFiles
static bool isNew = false;
#include "control_shared.h"

// *******************************************************************************************
//
//                                      The machine's commands
//
// *******************************************************************************************

static const char *const registerNames[] = { "AF","BC","DE","HL","IX","IY","SPL","SPS","PC","MB","ADL" };
#define REGISTERS       ((int)(sizeof(registerNames) / sizeof(registerNames[0])))

static void _Registers(void) {
    const uint32_t values[REGISTERS] = {
        (uint32_t)(ez80.a << 8 | ez80.f),ez80.r[EZ_BC].l,ez80.r[EZ_DE].l,ez80.r[EZ_HL].l,ez80.r[EZ_IX].l,ez80.r[EZ_IY].l,
        ez80.spl,ez80.sps,ez80.pc,ez80.mbase,ez80.adl
    };
    _Reply("OK");
    for (int i = 0;i < REGISTERS;i++) _AddText(" %X",(unsigned)values[i]);
}

static void _SetRegister(void) {
    uint32_t value;
    if (argumentCount < 3 || !_Number(2,&value)) { _Error("arguments",0);return; }
    char *r = arguments[1];
    for (char *p = r;*p != '\0';p++) *p = toupper(*p);
    int n = 0;
    while (n < REGISTERS && strcmp(r,registerNames[n]) != 0) n++;
    value &= 0xFFFFFF;
    switch (n) {
        case 0: ez80.a = value >> 8;ez80.f = value;break;
        case 1: ez80.r[EZ_BC].l = value;break;
        case 2: ez80.r[EZ_DE].l = value;break;
        case 3: ez80.r[EZ_HL].l = value;break;
        case 4: ez80.r[EZ_IX].l = value;break;
        case 5: ez80.r[EZ_IY].l = value;break;
        case 6: ez80.spl = value;break;
        case 7: ez80.sps = value;break;
        case 8: ez80.pc = value;break;
        case 9: ez80.mbase = value;break;
        case 10: ez80.adl = value != 0;break;
        default: _Error("register",0);return;
    }
    _Reply("OK");
}

/**
 * @brief      Press the keys that type some text.
 */
static void _Type(void) {
    const int count = (argumentCount > 1) ? _Bytes(1,data,MAX_DATA - 1) : 0;
    if (count <= 0) { _Error("arguments",0);return; }
    data[count] = '\0';
    KEYType((const char *)data);
    _Reply("OK");
}

static void _Set(void) {
    static const struct { const char *name;int (*get)(void);void (*set)(int on); } switches[] = {
        { "CARD",FILGetAll,FILSetAll },{ "ARROWS",PADGetArrows,PADSetArrows }
    };
    uint32_t n;
    const bool isGiven = _Number(2,&n);
    if (argumentCount < 2) { _Error("arguments",0);return; }
    if (strcmp(arguments[1],"KEYBOARD") == 0) {
        if (isGiven) KEYSetLayout(n);
        _Reply("OK");_AddText(" %X",KEYGetLayout());return;
    }
    for (int i = 0;i < 2;i++) if (strcmp(arguments[1],switches[i].name) == 0) {
        if (isGiven) switches[i].set(n != 0);
        _Reply("OK");_AddText(" %X",switches[i].get());return;
    }
    _Error("setting",0);
}

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) data[i] = MCHPeek(address + i);
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) MCHPoke(address + i,data[i]);
    _Reply("OK");
}

static void _Joystick(void) {
    uint32_t n,bits;
    if (!_Number(1,&n) || !_Number(2,&bits) || n >= PADS) { _Error("arguments",0);return; }
    PADHold(n,bits);
    _Reply("OK");
}

bool CTLHasNewProgram(void) { const bool was = isNew;isNew = false;return was; }

static void _Program(void) {
    char name[FS_MAXFILENAMESIZE+1];
    if (argumentCount > 1) {
        if (!_Name(1,name) || !MCHStart((strcmp(name,"-") == 0) ? "" : name)) { _Error("open",0);return; }
        isNew = true;
    }
    _Reply("OK ");
    _AddHex((const uint8_t *)MCHStarted(),strlen(MCHStarted()));
}

static void _Turbo(void) {
    uint32_t n;
    if (_Number(1,&n)) MCHSetTurbo(n != 0);
    _Reply("OK");_AddText(" %X",MCHGetTurbo());
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > MCH_MAX_SPEED) { _Error("arguments",0);return; }
        MCHSetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",MCHGetSpeed());
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    MCHRunFrames(frames);
    MCHDrawNextFrame();                                                            // (So a picture is of now.)
    _Reply("OK");
}

static void _Reset(void) { MCHReset();_Reply("OK"); }

static void _Statistics(void) {
    const MCHSTATISTICS *s = MCHGetStatistics();
    snprintf(reply,LINE_SIZE,"OK %llX %llX %llX %X %X %X %X",(unsigned long long)COMClockMicroseconds(),
             (unsigned long long)s->cycles,(unsigned long long)s->busy,(unsigned)s->frames,(unsigned)s->drawn,
             (unsigned)COMGetFreeSystemMemory(),MCH_FRAME_US);
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < 4) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK AGONCONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) { _Reply("OK");_AddText(" %d",MCHIsPaused());_AddText(" %X",MCHFramesLeft());_AddText(" %X",MCHGetStatistics()->frames); }
    else if (strcmp(word,"REGS") == 0) _Registers();
    else if (strcmp(word,"SETREG") == 0) _SetRegister();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"TYPING") == 0) { _Reply("OK");_AddText(" %X",KEYIsTyping()); }
    else if (strcmp(word,"SET") == 0) _Set();
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"JOYSTICK") == 0) _Joystick();
    else if (strcmp(word,"PROGRAM") == 0) _Program();
    else if (strcmp(word,"RESET") == 0) _Reset();
    else if (strcmp(word,"PAUSE") == 0) { MCHPause(true);MCHDrawNextFrame();_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { MCHPause(false);_Reply("OK"); }
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"TURBO") == 0) _Turbo();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (_SharedCommand(word)) { }
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    if (command == NULL) {
        char *lines = malloc(LINE_SIZE * 2 + MAX_DATA);
        if (lines == NULL) return;
        command = lines;reply = lines + LINE_SIZE;data = (uint8_t *)(lines + LINE_SIZE * 2);
    }
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}
