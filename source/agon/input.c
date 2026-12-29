// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, -press, and starting programs
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Escape     Turn it off and on
//      Ctrl-F12        Turbo
//
//      -press is for tests : "60:a 70:- 100:rb/l" holds player 1's first button from frame 60 to 70, then right and the second from frame 100,
//      when player 2 has left. The letters are u d l r a b.
//

#include <stdlib.h>
#include <string.h>
#include "agon.h"
#include "agon_module.h"
#ifdef CPU_DEBUGGER
#include "ez80_debugger.h"
#endif
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"

#define CTRL            (0x11)                                                      // Either

static volatile bool resetWanted = false,turboWanted = false;
static const char *presses = NULL;                                                  // What is left of -press

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (isDown && MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    if (isDown) DBGKeyPressed(code);
    #endif
    if (code == KEY_ESC && (modifiers & CTRL)) { if (isDown) resetWanted = true;return; }
    if (code == KEY_F12 && (modifiers & CTRL)) { if (isDown) turboWanted = true;return; }
    #ifdef CPU_DEBUGGER
    if (code == KEY_SCROLLLOCK || (isDown && DBGIsStopped())) return;
    #endif
    KEYChanged(code,modifiers,isDown);
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

bool INPStartFile(const char *name) {
    return MCHStart(name);
}

static const char letters[] = "udlrab";
static const uint32_t bits[] = { PAD_UP,PAD_DOWN,PAD_LEFT,PAD_RIGHT,PAD_A,PAD_B };

bool INPSetPresses(const char *text) {
    for (const char *p = text;*p != '\0';) {
        if (strtol(p,(char **)&p,10) < 0 || *p++ != ':') return false;
        p += strspn(p,"udlrab/-");
        if (*p != '\0' && *p++ != ' ') return false;
    }
    presses = text;
    return true;
}

void INPFrame(uint32_t frame) {
    while (presses != NULL && *presses != '\0') {
        char *p;
        if (frame < strtoul(presses,&p,10)) return;
        uint32_t held[2] = { 0,0 };
        int n = 0;
        for (p++;*p != '\0' && *p != ' ';p++) {
            if (*p == '/') n = 1;
            const char *letter = strchr(letters,*p);
            if (letter != NULL) held[n] |= bits[letter - letters];
        }
        PADHold(0,held[0]);PADHold(1,held[1]);
        presses = (*p == ' ') ? p + 1 : p;
    }
}

void INPUpdate(void) {
    if (turboWanted) { turboWanted = false;MCHSetTurbo(!MCHGetTurbo()); }
    if (resetWanted) { resetWanted = false;MCHReset(); }
}
