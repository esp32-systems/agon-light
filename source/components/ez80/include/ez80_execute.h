// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ez80_execute.h
//      Purpose :   eZ80 processor : running it. The machine includes this, so that its memory is built in.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//
//      Before it :
//          EZ80_READ(a)  EZ80_WRITE(a,d)       Memory. (a) has 24 bits.
//          EZ80_IN(p)    EZ80_OUT(p,d)         Ports, 16 bits. If one changes the interrupt line, EZ80SetIRQ() is seen before
//                                              the next instruction. EZ80_CYCLES() in them is how many have gone, of this run.
//
//      An instruction's length in cycles is that of its bytes, and those it reads and writes, and a few more. "long" and
//      "short" are the manual's L and S : whether the data has 24 bits or 16. mask and base are that. It is written so that
//      most instructions needn't ask.
//

#include "ez80.h"

#ifndef EZ80_CODE
#define EZ80_CODE
#endif

#define EZ80_CYCLES()   (ezLimit - ezLeft)
static int ezLimit,ezLeft;                                                          // While a port is used, only

#define R(n)            (s->r[n].l)
#define B8(n,h)         (s->r[n].b[h])
#define RB              B8(EZ_BC,1)
#define RC              B8(EZ_BC,0)
#define RD              B8(EZ_DE,1)
#define RE              B8(EZ_DE,0)
#define RH              B8(EZ_HL,1)
#define RL              B8(EZ_HL,0)
#define XH              B8(x,1)
#define XL              B8(x,0)
#define RA              (s->a)
#define RF              (s->f)

#define USE(n)          { left -= (n); }
#define ADDRESS(v)      (((v) & mask) | base)
#define FETCH(v)        { v = EZ80_READ(pc);pc++;USE(1); }
#define LOAD(a,v)       { v = EZ80_READ(a);USE(1); }
#define STORE(a,v)      { EZ80_WRITE((a),(v));USE(1); }
#define IMMEDIATE(v)    { uint32_t _b;FETCH(v);FETCH(_b);v |= _b << 8;if (immLong) { FETCH(_b);v |= _b << 16; } }
#define DISPLACED(v)    { uint32_t _b;FETCH(_b);v = ADDRESS(R(x) + (int8_t)_b); }
#define LOADW(a,v)      { const uint32_t _a = (a);uint32_t _b;LOAD(_a,v);LOAD(ADDRESS(_a + 1),_b);v |= _b << 8;if (isLong) { LOAD(ADDRESS(_a + 2),_b);v |= _b << 16; } }
#define STOREW(a,d)     { const uint32_t _a = (a),_v = (d);STORE(_a,(uint8_t)_v);STORE(ADDRESS(_a + 1),(uint8_t)(_v >> 8));if (isLong) STORE(ADDRESS(_a + 2),(uint8_t)(_v >> 16)); }
#define PUSHB(p,k,m,v)  { p = (p - 1) & (k);STORE(p | (m),(uint8_t)(v)); }
#define PUSHL(v)        PUSHB(s->spl,0xFFFFFF,0,v)                                   // A byte, on the long stack
#define PUSHS(v)        PUSHB(s->sps,0xFFFF,(uint32_t)s->mbase << 16,v)               // and on the short one
#define POPL(v)         { LOAD(s->spl,v);s->spl = (s->spl + 1) & 0xFFFFFF; }
#define POPS(v)         { LOAD(s->sps | ((uint32_t)s->mbase << 16),v);s->sps = (s->sps + 1) & 0xFFFF; }
#define PUSHW(d)        { const uint32_t _w = (d);if (isLong) { PUSHL(_w >> 16);PUSHL(_w >> 8);PUSHL(_w); } else { PUSHS(_w >> 8);PUSHS(_w); } }
#define POPW(v)         { uint32_t _b;if (isLong) { POPL(v);POPL(_b);v |= _b << 8;POPL(_b);v |= _b << 16; } else { POPS(v);POPS(_b);v |= _b << 8; } }
#define STACK           (*(isLong ? &s->spl : &s->sps))

#define SETPC(v)        { pc = s->adl ? ((v) & 0xFFFFFF) : (((v) & 0xFFFF) | ((uint32_t)s->mbase << 16)); }
#define JUMPED()        { redo = true;limit = left; }                               // The mode may have changed : look again
#define SOON()          { redo = true;limit = left; }

#define CC(c)           ((c) == 0 ? !(RF & EZ_FZ) : (c) == 1 ? (RF & EZ_FZ) : (c) == 2 ? !(RF & EZ_FC) : (c) == 3 ? (RF & EZ_FC) : \
                         (c) == 4 ? !(RF & EZ_FP) : (c) == 5 ? (RF & EZ_FP) : (c) == 6 ? !(RF & EZ_FS) : (RF & EZ_FS))

#define SZ(v)           (((v) & EZ_FS) | ((uint8_t)(v) == 0 ? EZ_FZ : 0))
#define ADDA(d,carry)   { const uint32_t _d = (d),_t = RA + _d + (carry),_x = RA ^ _d ^ _t; \
                          RF = SZ(_t) | (_x & EZ_FH) | (((_x >> 5) ^ (_x >> 6)) & EZ_FP) | (_t >> 8);RA = _t; }
#define SUBTRACT(d,carry,keep) { const uint32_t _d = (d),_t = RA - _d - (carry),_x = RA ^ _d ^ _t; \
                          RF = SZ(_t) | (_x & EZ_FH) | (((_x >> 5) ^ (_x >> 6)) & EZ_FP) | EZ_FN | ((_t >> 8) & 1);if (keep) RA = _t; }
#define AND(d)          { RA &= (d);RF = ez80Parity[RA] | EZ_FH; }
#define XOR(d)          { RA ^= (d);RF = ez80Parity[RA]; }
#define OR(d)           { RA |= (d);RF = ez80Parity[RA]; }
#define TEST(a,b)       { RF = ez80Parity[(uint8_t)((a) & (b))] | EZ_FH; }
#define INC8(v)         { const uint8_t _t = ++(v);RF = (RF & EZ_FC) | SZ(_t) | ((_t & 15) == 0 ? EZ_FH : 0) | (_t == 0x80 ? EZ_FP : 0); }
#define DEC8(v)         { const uint8_t _t = --(v);RF = (RF & EZ_FC) | SZ(_t) | ((_t & 15) == 15 ? EZ_FH : 0) | (_t == 0x7F ? EZ_FP : 0) | EZ_FN; }
#define ALU(op,d)       switch (op) { \
    case 0: ADDA(d,0);break;                case 1: ADDA(d,RF & EZ_FC);break;               case 2: SUBTRACT(d,0,true);break; \
    case 3: SUBTRACT(d,RF & EZ_FC,true);break;  case 4: AND(d);break;                       case 5: XOR(d);break; \
    case 6: OR(d);break;                    default: SUBTRACT(d,0,false);break; }

#define ADDW(to,d)      { const uint32_t _a = (to) & mask,_d = (d) & mask,_t = _a + _d; \
                          RF = (RF & (EZ_FS | EZ_FZ | EZ_FP)) | (((_a ^ _d ^ _t) >> 8) & EZ_FH) | (_t > mask ? EZ_FC : 0);to = _t & mask; }
#define SIGN_DOWN(v)    ((v) >> (isLong ? 16 : 8))
#define WORD_FLAGS(n)   { const uint32_t _x = _a ^ _d ^ _t,_y = SIGN_DOWN(_x); \
                          RF = (SIGN_DOWN(_t) & EZ_FS) | ((_t & mask) == 0 ? EZ_FZ : 0) | ((_x >> 8) & EZ_FH) | (((_y >> 5) ^ (_y >> 6)) & EZ_FP) | (n) | ((_y >> 8) & 1);R(EZ_HL) = _t & mask; }
#define ADCW(d)         { const uint32_t _a = R(EZ_HL) & mask,_d = (d) & mask,_t = _a + _d + (RF & EZ_FC);WORD_FLAGS(0); }
#define SBCW(d)         { const uint32_t _a = R(EZ_HL) & mask,_d = (d) & mask,_t = _a - _d - (RF & EZ_FC);WORD_FLAGS(EZ_FN); }

static inline __attribute__((always_inline)) uint8_t _EZRotate(int how,uint8_t v,uint8_t *flags) { // All the CB shifts
    uint8_t c = (how & 1) ? v & 1 : v >> 7,r;
    switch (how) {
        case 0: r = (v << 1) | c;break;
        case 1: r = (v >> 1) | (c << 7);break;
        case 2: r = (v << 1) | (*flags & EZ_FC);break;
        case 3: r = (v >> 1) | (*flags << 7);break;
        case 4: r = v << 1;break;
        case 5: r = (v >> 1) | (v & 0x80);break;
        default: r = v >> 1;break;
    }
    *flags = ez80Parity[r] | c;
    return r;
}

/**
 * @brief      Run for so many cycles, or a few more.
 *
 * @return     How many
 */
int EZ80_CODE EZ80Execute(int cycles) {
    EZ80STATE * const s = &ez80;
    uint32_t pc = s->pc,mask = 0,base = 0;
    bool isLong = false,immLong = false,redo = true;
    int prefix = -1;                                                                // Of this instruction : bits 0 is L, 1 is IL
    int left = cycles,limit = 0;                                                    // It stops to look at things when left <= limit
    uint32_t a,v;
    s->breakHit = false;
    goto look;

    while (true) {
        if (__builtin_expect(left <= limit,0)) {
look:       limit = 0;
            if (redo || prefix >= 0) {                                              // Back to what the mode says
                redo = false;prefix = -1;
                isLong = immLong = s->adl;
                mask = isLong ? 0xFFFFFF : 0xFFFF;base = isLong ? 0 : (uint32_t)s->mbase << 16;
            }
            if (s->afterEI) { s->afterEI = false;limit = left - 1;if (left <= 0) { s->afterEI = true;break; } }
            else if (s->lines != 0) {
                if (s->lines & EZ_LINE_STOP) { __atomic_fetch_and(&s->lines,(uint8_t)~EZ_LINE_STOP,__ATOMIC_RELAXED);break; }
                if (s->lines & EZ_LINE_NMI) {
                    __atomic_fetch_and(&s->lines,(uint8_t)~EZ_LINE_NMI,__ATOMIC_RELAXED);
                    s->halted = false;s->iff2 = s->iff1;s->iff1 = false;
                    if (s->adl || s->madl) {
                        if (s->adl) PUSHL(pc >> 16);
                        PUSHL(pc >> 8);PUSHL(pc);
                        if (s->madl) PUSHL(2 + s->adl);
                        s->adl = true;
                    } else { PUSHS(pc >> 8);PUSHS(pc); }
                    SETPC(0x66);redo = true;goto look;
                }
                if ((s->lines & EZ_LINE_IRQ) && s->iff1) {
                    s->halted = false;s->iff1 = s->iff2 = false;
                    a = (s->i << 8) | s->vector;
                    uint32_t top;
                    LOAD(a,v);LOAD(a + 1,top);v |= top << 8;USE(5);
                    if (s->madl) {
                        if (s->adl) { PUSHL(pc >> 16);PUSHL(pc >> 8);PUSHL(pc);PUSHL(3); }
                        else { PUSHL(pc >> 8);PUSHL(pc);PUSHL(2);s->adl = true; }
                    } else PUSHW(pc);
                    SETPC(v);redo = true;goto look;
                }
                if (s->lines & EZ_LINE_BREAK) {                                     // One instruction at a time
                    if (left <= 0) break;
                    if ((pc == s->breakAddress[0] || pc == s->breakAddress[1]) && left != cycles) { s->breakHit = true;break; }
                    limit = left - 1;
                }
            }
            if (left <= 0) break;
            if (s->halted) { left = 0;break; }
        }

        uint8_t op;
        FETCH(op);
again:  switch (op) {
            #define REG8(op0,reg)   case op0:
            // ---- 00 to 3F
            case 0x00: break;
            case 0x01: IMMEDIATE(v);R(EZ_BC) = v;break;
            case 0x11: IMMEDIATE(v);R(EZ_DE) = v;break;
            case 0x21: IMMEDIATE(v);R(EZ_HL) = v;break;
            case 0x31: IMMEDIATE(v);STACK = v;break;
            case 0x02: STORE(ADDRESS(R(EZ_BC)),RA);break;
            case 0x12: STORE(ADDRESS(R(EZ_DE)),RA);break;
            case 0x0A: LOAD(ADDRESS(R(EZ_BC)),RA);break;
            case 0x1A: LOAD(ADDRESS(R(EZ_DE)),RA);break;
            case 0x22: IMMEDIATE(a);STOREW(ADDRESS(a),R(EZ_HL));break;
            case 0x2A: IMMEDIATE(a);LOADW(ADDRESS(a),v);R(EZ_HL) = v;break;
            case 0x32: IMMEDIATE(a);STORE(ADDRESS(a),RA);break;
            case 0x3A: IMMEDIATE(a);LOAD(ADDRESS(a),RA);break;
            #define WORDS(n,reg) case 0x03 + n: reg = (reg + 1) & mask;break;    case 0x0B + n: reg = (reg - 1) & mask;break; \
                                 case 0x09 + n: ADDW(R(EZ_HL),reg);break;
            WORDS(0x00,R(EZ_BC)) WORDS(0x10,R(EZ_DE)) WORDS(0x20,R(EZ_HL)) WORDS(0x30,STACK)
            #define BYTES(n,reg) case 0x04 + n: INC8(reg);break;     case 0x05 + n: DEC8(reg);break;     case 0x06 + n: FETCH(reg);break;
            BYTES(0x00,RB) BYTES(0x08,RC) BYTES(0x10,RD) BYTES(0x18,RE) BYTES(0x20,RH) BYTES(0x28,RL) BYTES(0x38,RA)
            case 0x34: { uint8_t m;a = ADDRESS(R(EZ_HL));LOAD(a,m);INC8(m);STORE(a,m);USE(1);break; }
            case 0x35: { uint8_t m;a = ADDRESS(R(EZ_HL));LOAD(a,m);DEC8(m);STORE(a,m);USE(1);break; }
            case 0x36: FETCH(v);STORE(ADDRESS(R(EZ_HL)),v);break;
            #define KEEP (RF & (EZ_FS | EZ_FZ | EZ_FP))
            case 0x07: { const uint8_t c = RA >> 7;RA = (RA << 1) | c;RF = KEEP | c;break; }
            case 0x0F: { const uint8_t c = RA & 1;RA = (RA >> 1) | (c << 7);RF = KEEP | c;break; }
            case 0x17: { const uint8_t c = RA >> 7;RA = (RA << 1) | (RF & EZ_FC);RF = KEEP | c;break; }
            case 0x1F: { const uint8_t c = RA & 1;RA = (RA >> 1) | (RF << 7);RF = KEEP | c;break; }
            case 0x08: { uint8_t t = RA;RA = s->a2;s->a2 = t;t = RF;RF = s->f2;s->f2 = t;break; }
            case 0x10: FETCH(v);if (--RB != 0) { USE(2);pc = ADDRESS(pc + (int8_t)v); } break;
            case 0x18: FETCH(v);USE(1);pc = ADDRESS(pc + (int8_t)v);break;
            #define JR(o,c) case o: FETCH(v);if (c) { USE(2);pc = ADDRESS(pc + (int8_t)v); } break;
            JR(0x20,!(RF & EZ_FZ)) JR(0x28,RF & EZ_FZ) JR(0x30,!(RF & EZ_FC)) JR(0x38,RF & EZ_FC)
            case 0x27: {                                                            // DAA
                const uint8_t lo = RA & 15;
                const bool six = (RF & EZ_FH) || lo > 9,sixty = (RF & EZ_FC) || RA > 0x99;
                const uint8_t by = (six ? 6 : 0) + (sixty ? 0x60 : 0);
                const uint8_t half = (RF & EZ_FN) ? ((RF & EZ_FH) && lo < 6) : lo > 9;
                RA = (RF & EZ_FN) ? RA - by : RA + by;
                RF = ez80Parity[RA] | (RF & EZ_FN) | (half ? EZ_FH : 0) | (sixty ? EZ_FC : 0);
                break;
            }
            case 0x2F: RA = ~RA;RF |= EZ_FH | EZ_FN;break;
            case 0x37: RF = KEEP | EZ_FC;break;
            case 0x3F: RF = KEEP | ((RF & EZ_FC) ? EZ_FH : EZ_FC);break;
            // ---- 40 to 7F. Four of them are the suffixes.
            case 0x40: prefix = 0;goto suffix;
            case 0x49: prefix = 1;goto suffix;
            case 0x52: prefix = 2;goto suffix;
            case 0x5B: prefix = 3;
suffix:         isLong = prefix & 1;immLong = prefix >> 1;
                mask = isLong ? 0xFFFFFF : 0xFFFF;base = isLong ? 0 : (uint32_t)s->mbase << 16;
                FETCH(op);
                limit = left;                                                       // Look, when it is done
                goto again;
            #define TO(n,reg,own) case n + 0: if (own != 0) reg = RB;break;   case n + 1: if (own != 1) reg = RC;break; \
                                  case n + 2: if (own != 2) reg = RD;break;   case n + 3: if (own != 3) reg = RE;break; \
                                  case n + 4: if (own != 4) reg = RH;break;   case n + 5: if (own != 5) reg = RL;break; \
                                  case n + 6: LOAD(ADDRESS(R(EZ_HL)),reg);break;   case n + 7: if (own != 7) reg = RA;break;
            case 0x41: RB = RC;break;   case 0x42: RB = RD;break;   case 0x43: RB = RE;break;   case 0x44: RB = RH;break;
            case 0x45: RB = RL;break;   case 0x46: LOAD(ADDRESS(R(EZ_HL)),RB);break;    case 0x47: RB = RA;break;
            case 0x48: RC = RB;break;   case 0x4A: RC = RD;break;   case 0x4B: RC = RE;break;   case 0x4C: RC = RH;break;
            case 0x4D: RC = RL;break;   case 0x4E: LOAD(ADDRESS(R(EZ_HL)),RC);break;    case 0x4F: RC = RA;break;
            case 0x50: RD = RB;break;   case 0x51: RD = RC;break;   case 0x53: RD = RE;break;   case 0x54: RD = RH;break;
            case 0x55: RD = RL;break;   case 0x56: LOAD(ADDRESS(R(EZ_HL)),RD);break;    case 0x57: RD = RA;break;
            case 0x58: RE = RB;break;   case 0x59: RE = RC;break;   case 0x5A: RE = RD;break;   case 0x5C: RE = RH;break;
            case 0x5D: RE = RL;break;   case 0x5E: LOAD(ADDRESS(R(EZ_HL)),RE);break;    case 0x5F: RE = RA;break;
            TO(0x60,RH,4) TO(0x68,RL,5) TO(0x78,RA,7)
            #define PUT(n,reg) case 0x70 + n: STORE(ADDRESS(R(EZ_HL)),reg);break;
            PUT(0,RB) PUT(1,RC) PUT(2,RD) PUT(3,RE) PUT(4,RH) PUT(5,RL) PUT(7,RA)
            case 0x76: s->halted = true;SOON();break;
            // ---- 80 to BF
            #define SUMS(n,o) case n + 0: ALU(o,RB);break;   case n + 1: ALU(o,RC);break;   case n + 2: ALU(o,RD);break;   case n + 3: ALU(o,RE);break; \
                              case n + 4: ALU(o,RH);break;   case n + 5: ALU(o,RL);break;   case n + 7: ALU(o,RA);break; \
                              case n + 6: LOAD(ADDRESS(R(EZ_HL)),v);ALU(o,v);break;   case n + 0x46: FETCH(v);ALU(o,v);break;
            SUMS(0x80,0) SUMS(0x88,1) SUMS(0x90,2) SUMS(0x98,3) SUMS(0xA0,4) SUMS(0xA8,5) SUMS(0xB0,6) SUMS(0xB8,7)
            // ---- C0 to FF
            case 0xC0: case 0xC8: case 0xD0: case 0xD8: case 0xE0: case 0xE8: case 0xF0: case 0xF8:
                if (!CC((op >> 3) & 7)) { USE(1);break; }
                __attribute__((fallthrough));
            case 0xC9:
return_:        USE(2);
                if (prefix <= 0 || prefix == 2) { POPW(v);SETPC(v);break; }
                {                                                                   // RET.L : it was called with a suffix
                    uint32_t mode,b;
                    POPL(mode);
                    if (mode & 1) {
                        if (s->adl) { POPL(v);POPL(b);v |= b << 8;POPL(b);v |= b << 16; }
                        else { POPL(b);v = b << 16;POPS(b);v |= b;POPS(b);v |= b << 8; }
                        s->adl = true;
                    } else {
                        if (s->adl) { POPL(v);POPL(b); } else { POPS(v);POPS(b); }
                        v |= b << 8;s->adl = false;
                    }
                    SETPC(v);JUMPED();
                }
                break;
            #define STACKED(n,reg) case 0xC1 + n: POPW(v);reg = v;break;    case 0xC5 + n: PUSHW(reg);break;
            STACKED(0x00,R(EZ_BC)) STACKED(0x10,R(EZ_DE)) STACKED(0x20,R(EZ_HL))
            case 0xF1: POPW(v);RF = v;RA = v >> 8;break;
            case 0xF5: PUSHW((RA << 8) | RF);break;
            case 0xC2: case 0xCA: case 0xD2: case 0xDA: case 0xE2: case 0xEA: case 0xF2: case 0xFA:
                IMMEDIATE(a);
                if (!CC((op >> 3) & 7)) break;
                goto jump;
            case 0xC3:
                IMMEDIATE(a);
jump:           USE(1);
                if (prefix >= 0) { if (prefix == 3) s->adl = true; else if (prefix == 0) s->adl = false;JUMPED(); }
                SETPC(a);
                break;
            case 0xC4: case 0xCC: case 0xD4: case 0xDC: case 0xE4: case 0xEC: case 0xF4: case 0xFC:
                IMMEDIATE(a);
                if (!CC((op >> 3) & 7)) break;
                goto call;
            case 0xCD:
                IMMEDIATE(a);
call:           if (prefix < 0) { PUSHW(pc);SETPC(a);break; }
                if (s->adl) {
                    if (prefix < 2) { PUSHS(pc >> 8);PUSHS(pc);PUSHL(pc >> 16);PUSHL(3);s->adl = false; }
                    else { PUSHL(pc >> 16);PUSHL(pc >> 8);PUSHL(pc);if (prefix == 3) PUSHL(3); }
                } else if (prefix >= 2) { PUSHL(pc >> 8);PUSHL(pc);PUSHL(2);s->adl = true; }
                else if (prefix == 0) { PUSHS(pc >> 8);PUSHS(pc);PUSHL(2); }
                else { PUSHL(pc >> 8);PUSHL(pc); }
                SETPC(a);JUMPED();
                break;
            case 0xC7: case 0xCF: case 0xD7: case 0xDF: case 0xE7: case 0xEF: case 0xF7: case 0xFF:
                a = op & 0x38;
                if (prefix < 0) { PUSHW(pc);SETPC(a);break; }
                if (s->adl) {
                    if (prefix == 2) { PUSHS(pc >> 8);PUSHS(pc);PUSHL(pc >> 16);PUSHL(3);s->adl = false; }
                    else if (prefix != 0) { PUSHL(pc >> 16);PUSHL(pc >> 8);PUSHL(pc);PUSHL(3); }
                    else break;
                } else if (prefix & 1) { PUSHL(pc >> 8);PUSHL(pc);PUSHL(2);s->adl = true; }
                else { PUSHS(pc >> 8);PUSHS(pc);PUSHL(2); }
                SETPC(a);JUMPED();
                break;
            case 0xD9: for (int i = 0;i < 3;i++) { v = R(i);R(i) = s->alternate[i];s->alternate[i] = v; } break;
            case 0xE9: a = ADDRESS(R(EZ_HL));
jumpTo:         USE(1);
                if (prefix >= 0) { s->adl = isLong;JUMPED(); }
                pc = a;
                break;
            case 0xF9: STACK = R(EZ_HL) & mask;break;
            case 0xEB: v = R(EZ_HL) & mask;R(EZ_HL) = R(EZ_DE) & mask;R(EZ_DE) = v;break;
            case 0xE3: a = ADDRESS(STACK);LOADW(a,v);STOREW(a,R(EZ_HL));R(EZ_HL) = isLong ? v : (R(EZ_HL) & 0xFF0000) | v;break;
            case 0xF3: s->iff1 = s->iff2 = false;break;
            case 0xFB: s->iff1 = s->iff2 = true;s->afterEI = true;SOON();break;
            #define PORTS() { ezLimit = cycles;ezLeft = left; }
            #define IN(p,to) { PORTS();to = EZ80_IN(p);USE(1);SOON(); }
            #define OUT(p,d) { PORTS();EZ80_OUT((p),(d));USE(1);SOON(); }
            case 0xD3: FETCH(v);OUT((RA << 8) | v,RA);break;
            case 0xDB: FETCH(v);IN((RA << 8) | v,RA);break;

            // ---- CB : bits
            case 0xCB: {
                FETCH(op);
                if (op >= 0x30 && op <= 0x37) goto trap;
                uint8_t *to,m;
                switch (op & 7) {
                    case 0: to = &RB;break;  case 1: to = &RC;break;  case 2: to = &RD;break;  case 3: to = &RE;break;
                    case 4: to = &RH;break;  case 5: to = &RL;break;  case 7: to = &RA;break;
                    default: a = ADDRESS(R(EZ_HL));goto bitsInMemory;
                }
                if (op < 0x40) *to = _EZRotate((op >> 3) & 7,*to,&RF);
                else if (op < 0x80) { m = *to & (1 << ((op >> 3) & 7));RF = (RF & EZ_FC) | EZ_FH | (m == 0 ? EZ_FZ | EZ_FP : m & EZ_FS); }
                else if (op < 0xC0) *to &= ~(1 << ((op >> 3) & 7)); else *to |= 1 << ((op >> 3) & 7);
                break;
bitsInMemory:   LOAD(a,m);USE(1);
                if (op >= 0x40 && op < 0x80) { m &= 1 << ((op >> 3) & 7);RF = (RF & EZ_FC) | EZ_FH | (m == 0 ? EZ_FZ | EZ_FP : m & EZ_FS);break; }
                if (op < 0x40) m = _EZRotate((op >> 3) & 7,m,&RF);
                else if (op < 0xC0) m &= ~(1 << ((op >> 3) & 7)); else m |= 1 << ((op >> 3) & 7);
                STORE(a,m);
                break;
            }

            // ---- DD and FD : IX and IY
            case 0xDD: case 0xFD: {
                const int x = (op == 0xDD) ? EZ_IX : EZ_IY,other = EZ_IX + EZ_IY - x;
                uint8_t m;
                FETCH(op);
                switch (op) {
                    case 0x21: IMMEDIATE(v);R(x) = v;break;
                    case 0x22: IMMEDIATE(a);STOREW(ADDRESS(a),R(x));break;
                    case 0x2A: IMMEDIATE(a);LOADW(ADDRESS(a),v);R(x) = v;break;
                    case 0x23: R(x) = (R(x) + 1) & mask;break;
                    case 0x2B: R(x) = (R(x) - 1) & mask;break;
                    case 0x09: ADDW(R(x),R(EZ_BC));break;
                    case 0x19: ADDW(R(x),R(EZ_DE));break;
                    case 0x29: ADDW(R(x),R(x));break;
                    case 0x39: ADDW(R(x),STACK);break;
                    case 0x24: INC8(XH);break;   case 0x25: DEC8(XH);break;   case 0x26: FETCH(XH);break;
                    case 0x2C: INC8(XL);break;   case 0x2D: DEC8(XL);break;   case 0x2E: FETCH(XL);break;
                    case 0x34: DISPLACED(a);LOAD(a,m);INC8(m);STORE(a,m);USE(1);break;
                    case 0x35: DISPLACED(a);LOAD(a,m);DEC8(m);STORE(a,m);USE(1);break;
                    case 0x36: DISPLACED(a);FETCH(m);STORE(a,m);break;
                    #define PAIR(n,reg) case 0x07 + n: DISPLACED(a);LOADW(a,v);reg = v;break;   case 0x0F + n: DISPLACED(a);STOREW(a,reg);break;
                    PAIR(0x00,R(EZ_BC)) PAIR(0x10,R(EZ_DE)) PAIR(0x20,R(EZ_HL)) PAIR(0x30,R(x))
                    case 0x31: DISPLACED(a);LOADW(a,v);R(other) = v;break;
                    case 0x3E: DISPLACED(a);STOREW(a,R(other));break;
                    #define HALVES(n,reg) case n + 4: reg = XH;break;    case n + 5: reg = XL;break;
                    HALVES(0x40,RB) HALVES(0x48,RC) HALVES(0x50,RD) HALVES(0x58,RE) HALVES(0x78,RA)
                    #define HALF(n,reg) case n: reg = RB;break;     case n + 1: reg = RC;break;     case n + 2: reg = RD;break; \
                                        case n + 3: reg = RE;break; case n + 7: reg = RA;break;
                    HALF(0x60,XH) HALF(0x68,XL)
                    case 0x64: break;               case 0x65: XH = XL;break;
                    case 0x6C: XL = XH;break;       case 0x6D: break;
                    #define FROM(n,reg) case n: DISPLACED(a);LOAD(a,reg);break;
                    FROM(0x46,RB) FROM(0x4E,RC) FROM(0x56,RD) FROM(0x5E,RE) FROM(0x66,RH) FROM(0x6E,RL) FROM(0x7E,RA)
                    #define INTO(n,reg) case n: DISPLACED(a);STORE(a,reg);break;
                    INTO(0x70,RB) INTO(0x71,RC) INTO(0x72,RD) INTO(0x73,RE) INTO(0x74,RH) INTO(0x75,RL) INTO(0x77,RA)
                    case 0x84: case 0x8C: case 0x94: case 0x9C: case 0xA4: case 0xAC: case 0xB4: case 0xBC: m = XH;goto sum;
                    case 0x85: case 0x8D: case 0x95: case 0x9D: case 0xA5: case 0xAD: case 0xB5: case 0xBD: m = XL;goto sum;
                    case 0x86: case 0x8E: case 0x96: case 0x9E: case 0xA6: case 0xAE: case 0xB6: case 0xBE: DISPLACED(a);LOAD(a,m);
sum:                    ALU((op >> 3) & 7,m);break;
                    case 0xE1: POPW(v);R(x) = v;break;
                    case 0xE5: PUSHW(R(x));break;
                    case 0xE3: a = ADDRESS(STACK);LOADW(a,v);STOREW(a,R(x));R(x) = isLong ? v : (R(x) & 0xFF0000) | v;break;
                    case 0xE9: a = ADDRESS(R(x));goto jumpTo;
                    case 0xF9: STACK = R(x) & mask;break;
                    case 0xCB:
                        DISPLACED(a);FETCH(op);
                        if ((op & 7) != 6 || op == 0x36) { pc--;goto trap; }
                        goto bitsInMemory2;
                    default: goto trap;
                }
                break;
            }
bitsInMemory2: {
                uint8_t m;
                LOAD(a,m);
                if (op >= 0x40 && op < 0x80) { USE(1);m &= 1 << ((op >> 3) & 7);RF = (RF & EZ_FC) | EZ_FH | (m == 0 ? EZ_FZ | EZ_FP : m & EZ_FS);break; }
                if (op < 0x40) { USE(1);m = _EZRotate((op >> 3) & 7,m,&RF); }
                else if (op < 0xC0) m &= ~(1 << ((op >> 3) & 7)); else m |= 1 << ((op >> 3) & 7);
                STORE(a,m);
                break;
            }

            // ---- ED
            case 0xED: {
                uint8_t m;
                FETCH(op);
                switch (op) {
                    #define IOFLAGS(v)  { RF = (RF & EZ_FC) | ez80Parity[v]; }
                    #define IOT(n,reg)  case n: FETCH(v);IN(v,m);reg = m;IOFLAGS(m);break;          /* IN0, OUT0, IN, OUT, TST */ \
                                        case n + 0x40: IN(R(EZ_BC) & 0xFFFF,m);reg = m;IOFLAGS(m);break; \
                                        case n + 0x41: OUT(R(EZ_BC) & 0xFFFF,reg);break; \
                                        case n + 0x04: TEST(RA,reg);break;
                    IOT(0x00,RB) IOT(0x08,RC) IOT(0x10,RD) IOT(0x18,RE) IOT(0x20,RH) IOT(0x28,RL) IOT(0x38,RA)
                    #define OUT0(n,reg) case n: FETCH(v);OUT(v,reg);break;
                    OUT0(0x01,RB) OUT0(0x09,RC) OUT0(0x11,RD) OUT0(0x19,RE) OUT0(0x21,RH) OUT0(0x29,RL) OUT0(0x39,RA)
                    case 0x34: LOAD(ADDRESS(R(EZ_HL)),m);TEST(RA,m);break;
                    case 0x64: FETCH(m);TEST(RA,m);break;
                    case 0x74: { uint8_t n;FETCH(n);IN(RC,m);TEST(m,n);break; }
                    #define LEA(n,reg) case n: { const int x = EZ_IX;FETCH(v);reg = (R(x) + (int8_t)v) & mask;break; } \
                                       case n + 1: { const int x = EZ_IY;FETCH(v);reg = (R(x) + (int8_t)v) & mask;break; }
                    LEA(0x02,R(EZ_BC)) LEA(0x12,R(EZ_DE)) LEA(0x22,R(EZ_HL))
                    case 0x32: FETCH(v);R(EZ_IX) = (R(EZ_IX) + (int8_t)v) & mask;break;
                    case 0x33: FETCH(v);R(EZ_IY) = (R(EZ_IY) + (int8_t)v) & mask;break;
                    case 0x54: FETCH(v);R(EZ_IX) = (R(EZ_IY) + (int8_t)v) & mask;break;
                    case 0x55: FETCH(v);R(EZ_IY) = (R(EZ_IX) + (int8_t)v) & mask;break;
                    case 0x65: FETCH(v);v = (R(EZ_IX) + (int8_t)v) & mask;PUSHW(v);break;
                    case 0x66: FETCH(v);v = (R(EZ_IY) + (int8_t)v) & mask;PUSHW(v);break;
                    #define INDIRECT(n,reg) case 0x07 + n: LOADW(ADDRESS(R(EZ_HL)),v);reg = v;break;    case 0x0F + n: STOREW(ADDRESS(R(EZ_HL)),reg);break;
                    INDIRECT(0x00,R(EZ_BC)) INDIRECT(0x10,R(EZ_DE)) INDIRECT(0x20,R(EZ_HL)) INDIRECT(0x30,R(EZ_IX))
                    case 0x31: LOADW(ADDRESS(R(EZ_HL)),v);R(EZ_IY) = v;break;
                    case 0x3E: STOREW(ADDRESS(R(EZ_HL)),R(EZ_IY));break;
                    #define PAIRS(n,reg) case 0x42 + n: SBCW(reg);break;    case 0x4A + n: ADCW(reg);break; \
                                         case 0x43 + n: IMMEDIATE(a);STOREW(ADDRESS(a),reg);break;  case 0x4B + n: IMMEDIATE(a);LOADW(ADDRESS(a),v);reg = v;break;
                    PAIRS(0x00,R(EZ_BC)) PAIRS(0x10,R(EZ_DE)) PAIRS(0x20,R(EZ_HL)) PAIRS(0x30,STACK)
                    #define MLT(n,reg) case n: v = reg;reg = (v & 0xFF0000) | (((v >> 8) & 0xFF) * (v & 0xFF));USE(4);break;
                    MLT(0x4C,R(EZ_BC)) MLT(0x5C,R(EZ_DE)) MLT(0x6C,R(EZ_HL)) MLT(0x7C,STACK)
                    case 0x44: { const uint8_t t = RA;RA = 0;SUBTRACT(t,0,true);break; }
                    case 0x45: s->iff1 = s->iff2;SOON();goto return_;               // RETN
                    case 0x4D: goto return_;                                        // RETI
                    case 0x46: s->im = 0;break;     case 0x56: s->im = 1;break;     case 0x5E: s->im = 2;break;
                    case 0x47: s->i = RA;break;     case 0x4F: s->rTop = RA;break;
                    case 0x57: m = s->i;goto special;
                    case 0x5F: m = (s->rTop & 0x80) | ((s->totalCycles + cycles - left) & 0x7F); // Near enough. Programs only want a number.
special:                RA = m;RF = (RF & EZ_FC) | SZ(m) | (s->iff2 ? EZ_FP : 0);break;
                    case 0x6D: if (s->adl) s->mbase = RA;break;
                    case 0x6E: RA = s->mbase;break;
                    case 0x7D: s->madl = true;break;
                    case 0x7E: s->madl = false;break;
                    case 0x76: s->halted = true;SOON();break;                       // SLP
                    case 0x67: a = ADDRESS(R(EZ_HL));LOAD(a,m);STORE(a,(RA << 4) | (m >> 4));RA = (RA & 0xF0) | (m & 15);RF = (RF & EZ_FC) | ez80Parity[RA];USE(1);break;
                    case 0x6F: a = ADDRESS(R(EZ_HL));LOAD(a,m);STORE(a,(m << 4) | (RA & 15));RA = (RA & 0xF0) | (m >> 4);RF = (RF & EZ_FC) | ez80Parity[RA];USE(1);break;

                    #define STEP(reg,by) reg = (reg + (by)) & mask
                    case 0xA0: case 0xA8: case 0xB0: case 0xB8: {                   // LDI and so on
                        const int by = (op & 8) ? -1 : 1;
                        USE(1);
                        do {
                            LOAD(ADDRESS(R(EZ_HL)),m);STORE(ADDRESS(R(EZ_DE)),m);
                            STEP(R(EZ_HL),by);STEP(R(EZ_DE),by);STEP(R(EZ_BC),-1);
                            if (op < 0xB0 || R(EZ_BC) == 0) goto moved;
                            USE(1);
                        } while (left > 0 && s->lines == 0);
                        pc -= (prefix >= 0) ? 3 : 2;
moved:                  RF = (RF & (EZ_FS | EZ_FZ | EZ_FC)) | (R(EZ_BC) != 0 ? EZ_FP : 0);
                        break;
                    }
                    case 0xA1: case 0xA9: case 0xB1: case 0xB9: {                   // CPI and so on
                        const int by = (op & 8) ? -1 : 1;
                        LOAD(ADDRESS(R(EZ_HL)),m);USE(1);
                        const uint8_t t = RA - m,c = RF & EZ_FC;
                        STEP(R(EZ_HL),by);STEP(R(EZ_BC),-1);
                        RF = SZ(t) | ((RA ^ m ^ t) & EZ_FH) | (R(EZ_BC) != 0 ? EZ_FP : 0) | EZ_FN | c;
                        if (op >= 0xB0 && R(EZ_BC) != 0 && t != 0) { pc -= (prefix >= 0) ? 3 : 2;USE(-1); }
                        break;
                    }
                    #define NFLAG(z) RF = (RF & ~(EZ_FZ | EZ_FN)) | ((z) ? EZ_FZ : 0) | ((m & 0x80) ? EZ_FN : 0)
                    #define AGAIN(c) if (c) pc -= (prefix >= 0) ? 3 : 2
                    #define BLOCKIN(p) { const uint32_t _p = (p);IN(_p,m);STORE(ADDRESS(R(EZ_HL)),m); }
                    #define BLOCKOUT(p) { const uint32_t _p = (p);LOAD(ADDRESS(R(EZ_HL)),m);OUT(_p,m); }
                    case 0xA2: case 0xAA: case 0xB2: case 0xBA:                     // INI and so on
                        BLOCKIN(R(EZ_BC) & 0xFFFF);RB--;goto blockEnd;
                    case 0xA3: case 0xAB: case 0xB3: case 0xBB:                     // OUTI
                        BLOCKOUT(R(EZ_BC) & 0xFFFF);RB--;
blockEnd:               STEP(R(EZ_HL),(op & 8) ? -1 : 1);USE(1);
                        NFLAG(RB == 0);AGAIN(op >= 0xB0 && RB != 0);
                        break;
                    case 0x82: case 0x8A: case 0x92: case 0x9A:                     // INIM, on page 0, with C going on too
                        BLOCKIN(RC);goto blockM;
                    case 0x83: case 0x8B: case 0x93: case 0x9B:                     // OTIM
                        BLOCKOUT(RC);
blockM:                 STEP(R(EZ_HL),(op & 8) ? -1 : 1);RC += (op & 8) ? -1 : 1;USE(1);
                        if (!((op & 1) == 0 && (op & 0x10))) RF = SZ(RB - 1) | ((RB & 15) == 0 ? EZ_FH : 0);
                        RB--;
                        NFLAG(RB == 0);AGAIN((op & 0x10) && RB != 0);
                        break;
                    case 0x84: case 0x8C:                                           // INI2
                        BLOCKIN(R(EZ_BC) & 0xFFFF);goto block2;
                    case 0xA4: case 0xAC:                                           // OUTI2
                        BLOCKOUT(R(EZ_BC) & 0xFFFF);
block2:                 STEP(R(EZ_HL),(op & 8) ? -1 : 1);RC += (op & 8) ? -1 : 1;RB--;USE(1);
                        NFLAG(RB == 0);
                        break;
                    case 0x94: case 0x9C: case 0xC2: case 0xCA:                     // INI2R, INIRX : BC counts, DE is the port
                        BLOCKIN(R(EZ_DE) & 0xFFFF);goto blockX;
                    case 0xB4: case 0xBC: case 0xC3: case 0xCB:                     // OTI2R, OTIRX
                        BLOCKOUT(R(EZ_DE) & 0xFFFF);
blockX:                 STEP(R(EZ_HL),(op & 8) ? -1 : 1);if (op < 0xC0) STEP(R(EZ_DE),(op & 8) ? -1 : 1);
                        STEP(R(EZ_BC),-1);
                        NFLAG(R(EZ_BC) == 0);AGAIN(R(EZ_BC) != 0);
                        break;
                    default: goto trap;
                }
                break;
            }
trap:       pc--;                                                               // Not an instruction : it goes to 0. The bad byte's address is kept.
            prefix = -1;isLong = s->adl;
            PUSHW(pc);
            if (s->madl) PUSHL(2 + s->adl);
            SETPC(0);JUMPED();
            break;
        }
    }
    s->pc = pc;
    s->totalCycles += cycles - left;
    return cycles - left;
}

#undef R
#undef RA
#undef RB
#undef RC
#undef RD
#undef RE
#undef RF
#undef RH
#undef RL
#undef IN
#undef OUT
#undef CC
