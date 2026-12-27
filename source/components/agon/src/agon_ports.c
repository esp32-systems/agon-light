// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_ports.c
//      Purpose :   The eZ80F92's own devices, which are at its ports
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      9A-A5   ports B, C and D. B1 is the picture's vertical blank, and B4 chooses the card. C and D have the joysticks
//      80-91   six timers
//      B4-B5   where its own 8K of memory is
//      B8-BC   SPI, for the card
//      C0-C7   a UART, to the video processor
//      C8-CD   I2C, with nothing on it
//      D0-D7   a UART, to the connector, with nothing on it
//      E0-ED   the clock
//
//      What takes time is worked out from when it started, when it is looked at. So nothing has to be called all the time but
//      PRTUpdate(), when an interrupt might be due.
//

#include <string.h>
#include <time.h>
#include "common_module.h"
#include "agon_module.h"
#include "agon_local.h"
#include "vdp_module.h"

#define PORT_B          (0x9A)
#define TIMERS          (6)
#define NEVER           (INT64_MAX)

static uint8_t regs[256];                                                           // What was written, for those that only keep it
uint8_t prtChipPage = 0xFF;
bool prtChipOn = true;

// *******************************************************************************************
//
//                                         The timers
//
// *******************************************************************************************

typedef struct { uint8_t control;bool isDue;uint16_t reload;int64_t end;uint16_t count; } TIMER; // "end" is when it gets to 0
static TIMER timers[TIMERS];

static int _Divide(const TIMER *t) { static const int by[] = { 4,16,64,256 };return by[(t->control >> 2) & 3]; }
static int64_t _Period(const TIMER *t) { return (int64_t)(t->reload ? t->reload : 65536) * _Divide(t); }

static void _TimerUpdate(TIMER *t,int64_t now) {
    if (!(t->control & 1) || now < t->end) return;
    t->isDue = true;
    if (t->control & 0x10) t->end += ((now - t->end) / _Period(t) + 1) * _Period(t);
    else { t->control &= ~1;t->count = 0; }
}

static uint16_t _TimerCount(TIMER *t,int64_t now) {
    _TimerUpdate(t,now);
    return (t->control & 1) ? (t->end - now + _Divide(t) - 1) / _Divide(t) : t->count;
}

static void _TimerWrite(TIMER *t,int reg,uint8_t d,int64_t now) {
    if (reg == 1) { t->reload = (t->reload & 0xFF00) | d;return; }
    if (reg == 2) { t->reload = (t->reload & 0x00FF) | (d << 8);return; }
    const uint16_t count = _TimerCount(t,now);
    const bool wasOn = t->control & 1;
    t->control = d & 0x7F;t->count = count;
    if (d & 2) t->end = now + _Period(t);                                           // From the start
    else if (!wasOn || (d & 1)) t->end = now + (int64_t)(count ? count : 65536) * _Divide(t);
    if ((d & 2) && !(d & 1)) t->count = t->reload;
}

// *******************************************************************************************
//
//                                         The UARTs
//
// *******************************************************************************************

#define FIFO            (16)

typedef struct {
    uint8_t in[FIFO];
    int count,out;
    uint8_t enable,line,modem,scratch;
    uint16_t divide;
    int64_t sent,next;                                                              // When the last byte will have gone, and when another can come
    bool isEmptied;                                                                 // It has nothing to send, and hasn't said so
} UART;
static UART uarts[2];

static int _ByteTime(const UART *u) { return (u->divide ? u->divide : 1) * 16 * 10; }

static void _UARTUpdate(int n,int64_t now) {
    UART *u = &uarts[n];
    if (n == 0) while (u->count < FIFO && now >= u->next) {
        const int c = VDPReceive();
        if (c < 0) { u->next = now;break; }
        u->in[(u->out + u->count++) % FIFO] = c;
        u->next = ((now - u->next > _ByteTime(u)) ? now : u->next) + _ByteTime(u);
        if (now < u->next) break;
    }
}

static int _UARTCause(int n,int64_t now) {                                          // As its identification register has it
    UART *u = &uarts[n];
    if ((u->enable & 1) && u->count != 0) return 0x04;
    if ((u->enable & 2) && u->isEmptied && now >= u->sent) return 0x02;
    return 0x01;
}

static bool _CanSend(int n) { return (n == 0) ? VDPIsReady() : true; }

static uint8_t _UARTRead(int n,int reg,int64_t now,bool isLook) {
    UART *u = &uarts[n];
    if (!isLook) _UARTUpdate(n,now);
    switch (reg) {
        case 0: {
            if (u->line & 0x80) return u->divide;
            if (u->count == 0) return 0;
            const uint8_t b = u->in[u->out];
            if (!isLook) { u->out = (u->out + 1) % FIFO;u->count--; }
            return b;
        }
        case 1: return (u->line & 0x80) ? u->divide >> 8 : u->enable;
        case 2: { const int c = _UARTCause(n,now);if (c == 2 && !isLook) u->isEmptied = false;return 0xC0 | c; }
        case 3: return u->line;
        case 4: return u->modem;
        case 5: return (u->count ? 0x01 : 0) | ((now + (FIFO - 1) * _ByteTime(u) >= u->sent) ? 0x20 : 0) | ((now >= u->sent) ? 0x40 : 0);
        case 6: return _CanSend(n) ? 0x10 : 0x00;
        default: return u->scratch;
    }
}

static void _UARTWrite(int n,int reg,uint8_t d,int64_t now) {
    UART *u = &uarts[n];
    switch (reg) {
        case 0:
            if (u->line & 0x80) { u->divide = (u->divide & 0xFF00) | d;break; }
            if (n == 0) VDPSend(d);
            u->sent = ((u->sent > now) ? u->sent : now) + _ByteTime(u);u->isEmptied = true;
            break;
        case 1: if (u->line & 0x80) u->divide = (u->divide & 0xFF) | (d << 8); else { u->enable = d;if (d & 2) u->isEmptied = true; }break;
        case 2: if (d & 2) u->count = 0;break;
        case 3: u->line = d;break;
        case 4: u->modem = d;break;
        case 7: u->scratch = d;break;
    }
}

// *******************************************************************************************
//
//                                         Ports B, C and D
//
// *******************************************************************************************

typedef struct { uint8_t data,isInput,alternate1,alternate2,due,was; } GPIO;
static GPIO gpios[3];
static bool isBlank = false;

static uint8_t _Pins(int n) {                                                       // What is on them from outside
    if (n == 0) return 0xFD | (isBlank ? 0x02 : 0);
    const uint8_t pads = PADPort(n - 1);
    return (n == 2) ? (pads & ~0x08) | (VDPIsReady() ? 0 : 0x08) : pads;            // D3 is the serial link's "clear to send". C3 is a joystick's.
}

static uint8_t _PortRead(int n) {
    const GPIO *g = &gpios[n];
    const uint8_t isOutput = ~g->isInput & ~(g->alternate1 & g->alternate2) & ~g->alternate2;
    return (g->data & isOutput) | (_Pins(n) & ~isOutput);
}

/**
 * @brief      Its interrupts : a pin's mode is a bit of each of its four registers.
 */
static void _PortUpdate(int n) {
    GPIO *g = &gpios[n];
    const uint8_t pins = _Pins(n),rises = pins & ~g->was,falls = ~pins & g->was;
    const uint8_t both = g->alternate2 & ~g->alternate1 & ~g->isInput;              // Mode 6 : either edge
    const uint8_t level = g->alternate2 & g->alternate1 & ~g->isInput,edge = g->alternate2 & g->alternate1 & g->isInput;
    g->was = pins;
    g->due |= (both & (rises | falls)) | (edge & ((g->data & rises) | (~g->data & falls)));
    g->due = (g->due & ~level) | (level & ((g->data & pins) | (~g->data & ~pins)));
    g->due &= both | level | edge;
}

static void _PortWrite(int n,int reg,uint8_t d) {
    GPIO *g = &gpios[n];
    if (reg == 0) { g->data = d;g->due &= ~d; }                                     // Writing a 1 clears its interrupt.
    if (reg == 1) g->isInput = d;
    if (reg == 2) g->alternate1 = d;
    if (reg == 3) g->alternate2 = d;
    _PortUpdate(n);
}

void PRTVerticalSync(bool on) { isBlank = on;_PortUpdate(0); }

// *******************************************************************************************
//
//                                         The others
//
// *******************************************************************************************

static uint8_t spiBack = 0xFF,i2cState = 0xF8;

static uint8_t _Clock(int reg) {
    const time_t now = time(NULL);
    const struct tm *t = localtime(&now);
    int v = 0;
    switch (reg) {
        case 0: v = t->tm_sec;break;
        case 1: v = t->tm_min;break;
        case 2: v = t->tm_hour;break;
        case 3: return t->tm_wday + 1;
        case 4: v = t->tm_mday;break;
        case 5: v = t->tm_mon + 1;break;
        case 6: v = t->tm_year % 100;break;
        case 7: v = 19 + t->tm_year / 100;break;
    }
    return (regs[0xED] & 0x20) ? (v / 10) << 4 | v % 10 : v;
}

static uint8_t _I2C(int reg) {
    if (reg == 3) return regs[0xCB] | ((i2cState != 0xF8) ? 0x08 : 0);
    return (reg == 4) ? i2cState : regs[0xC8 + reg];
}

static void _I2CWrite(int reg,uint8_t d) {
    regs[0xC8 + reg] = d;
    if (reg != 3) return;
    if (d & 0x20) { i2cState = 0x08;regs[0xCB] &= ~0x20; }                          // Start
    else if (d & 0x10) { i2cState = 0xF8;regs[0xCB] &= ~0x10; }                     // Stop
    else if (!(d & 0x08) && i2cState == 0x08) i2cState = (regs[0xCA] & 1) ? 0x48 : 0x20; // Nothing has that address.
}

static uint8_t _Read(uint8_t p,int64_t now,bool isLook) {
    if (p >= 0x80 && p < 0x80 + TIMERS * 3) {
        TIMER *t = &timers[(p - 0x80) / 3];
        const uint16_t count = _TimerCount(t,now);
        if ((p - 0x80) % 3 != 0) return count >> (((p - 0x80) % 3 - 1) * 8);
        const uint8_t v = t->control | (t->isDue ? 0x80 : 0);
        if (!isLook) t->isDue = false;                                              // Looking clears it
        return v;
    }
    if (p >= PORT_B && p < PORT_B + 12) {
        const GPIO *g = &gpios[(p - PORT_B) >> 2];
        switch ((p - PORT_B) & 3) { case 0: return _PortRead((p - PORT_B) >> 2);case 1: return g->isInput;case 2: return g->alternate1;default: return g->alternate2; }
    }
    if (p >= 0xC0 && p <= 0xC7) return _UARTRead(0,p & 7,now,isLook);
    if (p >= 0xD0 && p <= 0xD7) return _UARTRead(1,p & 7,now,isLook);
    if (p >= 0xC8 && p <= 0xCD) return _I2C(p - 0xC8);
    if (p == 0xBB) return 0x80;                                                     // It is always done by the time that is asked.
    if (p == 0xBC) return spiBack;
    if (p >= 0xE0 && p <= 0xE7) return _Clock(p - 0xE0);
    return regs[p];
}

uint8_t PRTPeek(uint8_t p) { return _Read(p,MCHNow(),true); }

uint8_t PRTRead(uint8_t p) {
    const int64_t now = MCHNow();
    const uint8_t v = _Read(p,now,false);
    if (p < 0x9A || p >= 0xC0) PRTUpdate(now);
    return v;
}

void PRTWrite(uint8_t p,uint8_t d) {
    const int64_t now = MCHNow();
    regs[p] = d;
    if (p >= 0x80 && p < 0x80 + TIMERS * 3) _TimerWrite(&timers[(p - 0x80) / 3],(p - 0x80) % 3,d,now);
    else if (p >= PORT_B && p < PORT_B + 12) _PortWrite((p - PORT_B) >> 2,(p - PORT_B) & 3,d);
    else if (p >= 0xC0 && p <= 0xC7) _UARTWrite(0,p & 7,d,now);
    else if (p >= 0xD0 && p <= 0xD7) _UARTWrite(1,p & 7,d,now);
    else if (p >= 0xC8 && p <= 0xCD) _I2CWrite(p - 0xC8,d);
    else if (p == 0xBC) spiBack = CRDExchange(d,!(gpios[0].data & 0x10));
    else if (p == 0xB4) prtChipOn = d & 0x80;
    else if (p == 0xB5) prtChipPage = d;
    else if (p == FF_PORT) FILCall(d);
    PRTUpdate(now);
}

/**
 * @brief      The first of them that wants an interrupt gets one.
 */
void PRTUpdate(int64_t now) {
    int vector = -1;
    for (int i = 0;i < TIMERS && vector < 0;i++) {
        _TimerUpdate(&timers[i],now);
        if (timers[i].isDue && (timers[i].control & 0x40)) vector = 0x0A + i * 2;
    }
    for (int n = 0;n < 2 && vector < 0;n++) {
        _UARTUpdate(n,now);
        if (_UARTCause(n,now) != 1) vector = 0x18 + n * 2;
    }
    if (vector < 0 && (regs[0xCB] & 0x80) && i2cState != 0xF8) vector = 0x1C;
    for (int n = 0;n < 3 && vector < 0;n++) if (gpios[n].due != 0) vector = 0x30 + n * 16 + __builtin_ctz(gpios[n].due) * 2;
    EZ80SetIRQ(vector);
}

int64_t PRTNext(int64_t now,int64_t until) {
    for (int i = 0;i < TIMERS;i++) if ((timers[i].control & 0x41) == 0x41 && timers[i].end < until) until = timers[i].end;
    if ((uarts[0].enable & 1) && uarts[0].next < until && uarts[0].next > now) until = uarts[0].next;
    for (int n = 0;n < 2;n++) if ((uarts[n].enable & 2) && uarts[n].isEmptied && uarts[n].sent < until) until = uarts[n].sent;
    return (until > now) ? until : now + 1;
}

void PRTReset(void) {
    memset(regs,0,sizeof(regs));memset(timers,0,sizeof(timers));memset(uarts,0,sizeof(uarts));memset(gpios,0,sizeof(gpios));
    for (int i = 0;i < 3;i++) gpios[i].isInput = 0xFF;
    for (int i = 0;i < 2;i++) { uarts[i].divide = 2;uarts[i].sent = uarts[i].next = MCHNow(); }
    prtChipPage = 0xFF;prtChipOn = true;spiBack = 0xFF;i2cState = 0xF8;isBlank = false;
    regs[0xB4] = 0xC0;regs[0xB5] = 0xFF;regs[0xF7] = 0;regs[0xF8] = 0x88;
    CRDReset();FILReset();
    EZ80SetIRQ(-1);
}
