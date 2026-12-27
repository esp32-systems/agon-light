// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_input.c
//      Purpose :   The keyboard, mouse and joysticks
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Joysticks are on ports C and D, where a bit is 0 when it is held. The first has the odd ones and the second the even :
//      C 0-1 up, 2-3 down, 4-5 left, 6-7 right, and D 4-5 and 6-7 its two buttons.
//

#include <string.h>
#include "common_module.h"
#include "keyboard_module.h"
#include "hid_module.h"
#include "usb_keycodes.h"
#include "agon_module.h"
#include "vdp_module.h"

static bool hasArrows = false;
static uint32_t held[PADS];
static uint8_t ports[2] = { 0xFF,0xFF };
static int layout = 0;

void PADHold(int n,uint32_t b) { held[n % PADS] = b; }
void PADSetArrows(int on) { hasArrows = on != 0; }
int PADGetArrows(void) { return hasArrows; }
uint8_t PADPort(int port) { return ports[port]; }

static uint32_t _Pad(int n) {
    const HIDGAMEPAD *g = HIDReadGamepad(n);
    uint32_t b = held[n];
    if (g != NULL && g->connected) b |= ((g->dy < 0) ? PAD_UP : 0) | ((g->dy > 0) ? PAD_DOWN : 0) | ((g->dx < 0) ? PAD_LEFT : 0) |
                                        ((g->dx > 0) ? PAD_RIGHT : 0) | ((g->buttons & HIDPAD_A) ? PAD_A : 0) | ((g->buttons & HIDPAD_B) ? PAD_B : 0);
    if (n == 0 && hasArrows) {
        static const struct { uint8_t code;uint8_t button; } keys[] = {
            { KEY_UP,PAD_UP },{ KEY_DOWN,PAD_DOWN },{ KEY_LEFT,PAD_LEFT },{ KEY_RIGHT,PAD_RIGHT },{ KEY_SPACE,PAD_A },{ KEY_ENTER,PAD_B }
        };
        for (int k = 0;k < 6;k++) if (KBDIsUSBKeyDown(keys[k].code)) b |= keys[k].button;
    }
    return b;
}

// *******************************************************************************************
//
//                                      The keyboard
//
// *******************************************************************************************

static const char *typed = "";                                                      // What is left
static char typedText[1024];
static int typeWait = 0;
static uint8_t typeCode = 0,typeShift = 0;

void KEYChanged(uint8_t code,uint8_t modifiers,bool isDown) { VDPKey(code,modifiers,isDown); }
void KEYType(const char *text) { snprintf(typedText,sizeof(typedText),"%s",text);typed = typedText; }
bool KEYIsTyping(void) { return *typed != '\0' || typeCode != 0; }
void KEYSetLayout(int n) { layout = (VDPLayoutName(n) != NULL) ? n : 0; }
int KEYGetLayout(void) { return layout; }

static void _Type(void) {
    if (typeWait > 0) { typeWait--;return; }
    typeWait = 1;
    if (typeCode != 0) { VDPKey(typeCode,typeShift,false);typeCode = 0;return; }
    if (*typed == '\0' || !VDPFindKey(*typed,&typeCode,&typeShift)) { if (*typed != '\0') typed++;return; }
    if (*typed++ == '\n') typeWait = 6;
    VDPKey(typeCode,typeShift,true);
}

void PADUpdate(void) {
    int32_t x = 0,y = 0,atX,atY,down = 0;
    static int32_t lastDown = 0;
    ports[0] = ports[1] = 0xFF;
    for (int n = 0;n < PADS;n++) {
        const uint32_t b = _Pad(n);
        const int s = 1 - n;
        for (int i = 0;i < 4;i++) if (b & (1 << i)) ports[0] &= ~(1 << (i * 2 + s));
        if (b & PAD_A) ports[1] &= ~(0x10 << s);
        if (b & PAD_B) ports[1] &= ~(0x40 << s);
    }
    HIDGetMouseMovement(&x,&y);
    HIDGetMouseStatus(&atX,&atY,&down);
    const int wheel = HIDGetMouseWheel();
    if (x != 0 || y != 0 || wheel != 0 || down != lastDown) VDPMouse(x,y,wheel,down);
    lastDown = down;
    _Type();
}
