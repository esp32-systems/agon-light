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
//          EZ80_CODE_AT(a)                     The bytes of the instructions from here on are at this + a. A jump asks, and what
//                                              follows it doesn't. Those after the end of some memory have to be FF, and 128 of
//                                              them for a relative jump.
//      and may have
//          EZ80_BEGIN                          Declarations, before the rest
//          EZ80_READS_AT(a), EZ80_WRITES_AT(a) Where the 4 bytes from there are, if they are only memory, or NULL. Words are quicker
//                                              like this, if the host can read and write them at any address.
//
//      The program counter is a pointer, "at", and there are cycles left until it gets to "end" : so each byte of an instruction
//      is a cycle without anything to count. Anything else that takes time brings the end nearer.
//
//      An instruction's length in cycles is that of its bytes, and those it reads and writes, and a few more. "long" and
//      "short" are the manual's L and S : whether the data has 24 bits or 16. mask and base are that. It is written so that
//      most instructions needn't ask.
//

#include <stddef.h>
#include "ez80.h"

#ifndef EZ80_CODE
#define EZ80_CODE
#endif

#ifndef EZ80_BEGIN
#define EZ80_BEGIN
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
#define RA              (accumulator)                                              // These two are kept in the host's registers
#define RF              (flags)

#ifndef EZ80_READS_AT
#define EZ80_READS_AT(a) NULL
#define EZ80_WRITES_AT(a) NULL
#endif
typedef uint32_t __attribute__((aligned(1),may_alias)) EZ_ANY32;                     // At any address
typedef uint16_t __attribute__((aligned(1),may_alias)) EZ_ANY16;

#define LEFT            ((int)(end - at))
#define USE(n)          { end -= (n); }
#define WHERE           ((uint32_t)(at - code))
#define GOTO(v)         { const uint32_t _to = (v);const int _left = LEFT;code = EZ80_CODE_AT(_to);at = code + _to;end = at + _left; }
#define RELATIVE(v)     { const int _by = (int8_t)(v);at += _by;end += _by; }         // The cycles left are the same
#define HOLD(n)         { kept += LEFT - (n);end = at + (n); }                      // Look again in so many cycles
#define ADDRESS(v)      (((v) & mask) | base)
#define FETCH(v)        { v = *at++; }
#define LOAD(a,v)       { v = EZ80_READ(a);USE(1); }
#define STORE(a,v)      { EZ80_WRITE((a),(v));USE(1); }
#define IMMEDIATE(v)    { if (immLong) { v = *(const EZ_ANY32 *)at & 0xFFFFFF;at += 3; } else { v = at[0] | (at[1] << 8);at += 2; } } // The host is little endian
#define DISPLACED(v)    { uint32_t _b;FETCH(_b);v = ADDRESS(R(x) + (int8_t)_b); }
#define LOADW(a,v)      { const uint32_t _a = (a);const uint8_t *_p; \
                          if (isLong && (_p = EZ80_READS_AT(_a)) != NULL) { v = *(const EZ_ANY32 *)_p & 0xFFFFFF;USE(3); } else { \
                              uint32_t _b; \
                              LOAD(_a,v);LOAD(ADDRESS(_a + 1),_b);v |= _b << 8;if (isLong) { LOAD(ADDRESS(_a + 2),_b);v |= _b << 16; } \
                          } }
#define STOREW(a,d)     { const uint32_t _a = (a),_v = (d);uint8_t *_p; \
                          if (isLong && (_p = EZ80_WRITES_AT(_a)) != NULL) { *(EZ_ANY16 *)_p = _v;_p[2] = _v >> 16;USE(3); } else { \
                              STORE(_a,(uint8_t)_v);STORE(ADDRESS(_a + 1),(uint8_t)(_v >> 8));if (isLong) STORE(ADDRESS(_a + 2),(uint8_t)(_v >> 16)); \
                          } }
#define PUSHB(p,k,m,v)  { p = (p - 1) & (k);STORE(p | (m),(uint8_t)(v)); }
#define PUSHL(v)        PUSHB(s->spl,0xFFFFFF,0,v)                                   // A byte, on the long stack
#define PUSHS(v)        PUSHB(s->sps,0xFFFF,(uint32_t)s->mbase << 16,v)               // and on the short one
#define POPL(v)         { LOAD(s->spl,v);s->spl = (s->spl + 1) & 0xFFFFFF; }
#define POPS(v)         { LOAD(s->sps | ((uint32_t)s->mbase << 16),v);s->sps = (s->sps + 1) & 0xFFFF; }
#define PUSHW(d)        { const uint32_t _w = (d);uint32_t _s; \
                          if (isLong) _s = s->spl = (s->spl - 3) & 0xFFFFFF; else { s->sps = (s->sps - 2) & 0xFFFF;_s = s->sps | base; } \
                          STOREW(_s,_w); }
#define POPW(v)         { uint32_t _s; \
                          if (isLong) { _s = s->spl;s->spl = (_s + 3) & 0xFFFFFF; } else { _s = s->sps | base;s->sps = (s->sps + 2) & 0xFFFF; } \
                          LOADW(_s,v); }
#define STACK           (*(isLong ? &s->spl : &s->sps))

#define SETPC(v)        GOTO(s->adl ? ((v) & 0xFFFFFF) : (((v) & 0xFFFF) | ((uint32_t)s->mbase << 16)))
#define JUMPED()        { redo = true;HOLD(0); }                               // The mode may have changed : look again
#define SOON()          { redo = true;HOLD(0); }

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

static const uint8_t where[8] = {                                                   // Each register, in EZ80STATE
    offsetof(EZ80STATE,r) + EZ_BC * 4 + 1,offsetof(EZ80STATE,r) + EZ_BC * 4,offsetof(EZ80STATE,r) + EZ_DE * 4 + 1,offsetof(EZ80STATE,r) + EZ_DE * 4,
    offsetof(EZ80STATE,r) + EZ_HL * 4 + 1,offsetof(EZ80STATE,r) + EZ_HL * 4,0,offsetof(EZ80STATE,a)
};

/**
 * @brief      Run for so many cycles, or a few more.
 *
 * @return     How many
 */
int EZ80_CODE EZ80Execute(int cycles) {
    EZ80STATE * const s = &ez80;
    uint32_t mask = 0,base = 0;
    bool isLong = false,immLong = false,redo = true;
    uint8_t accumulator = s->a,flags = s->f,op;
    int prefix = -1;                                                                // Of this instruction : bits 0 is L, 1 is IL
    int kept = 0;                                                                   // Cycles left, after the end
    uint32_t a,v;
    EZ80_BEGIN
    #define ROW(h) &&op##h##0,&&op##h##1,&&op##h##2,&&op##h##3,&&op##h##4,&&op##h##5,&&op##h##6,&&op##h##7, \
                   &&op##h##8,&&op##h##9,&&op##h##A,&&op##h##B,&&op##h##C,&&op##h##D,&&op##h##E,&&op##h##F
    static const void * const jump[256] = { ROW(0),ROW(1),ROW(2),ROW(3),ROW(4),ROW(5),ROW(6),ROW(7),
                                            ROW(8),ROW(9),ROW(A),ROW(B),ROW(C),ROW(D),ROW(E),ROW(F) };
    const uint8_t *code = EZ80_CODE_AT(s->pc),*at = code + s->pc,*end = at + cycles;
    const void * const *jumps = jump;
    __asm__ ("" : "+r"(jumps));                                                     // So that it is kept in a register
    s->breakHit = false;
    goto look;

    #define OP(n)   op##n:
    #define DONE    { if (__builtin_expect(at >= end,0)) goto look;FETCH(op);goto *jumps[op]; } // Each goes on to the next itself

    {
        {
look:       end += kept;kept = 0;
            if (redo || prefix >= 0) {                                              // Back to what the mode says
                redo = false;prefix = -1;
                isLong = immLong = s->adl;
                mask = isLong ? 0xFFFFFF : 0xFFFF;base = isLong ? 0 : (uint32_t)s->mbase << 16;
            }
            if (s->afterEI) { if (LEFT <= 0) goto finished;s->afterEI = false;HOLD(1); }
            else if (s->lines != 0) {
                if (s->lines & EZ_LINE_STOP) { __atomic_fetch_and(&s->lines,(uint8_t)~EZ_LINE_STOP,__ATOMIC_RELAXED);goto finished; }
                if (s->lines & EZ_LINE_NMI) {
                    __atomic_fetch_and(&s->lines,(uint8_t)~EZ_LINE_NMI,__ATOMIC_RELAXED);
                    s->halted = false;s->iff2 = s->iff1;s->iff1 = false;
                    if (s->adl || s->madl) {
                        if (s->adl) PUSHL(WHERE >> 16);
                        PUSHL(WHERE >> 8);PUSHL(WHERE);
                        if (s->madl) PUSHL(2 + s->adl);
                        s->adl = true;
                    } else { PUSHS(WHERE >> 8);PUSHS(WHERE); }
                    SETPC(0x66);redo = true;goto look;
                }
                if ((s->lines & EZ_LINE_IRQ) && s->iff1) {
                    s->halted = false;s->iff1 = s->iff2 = false;
                    a = (s->i << 8) | s->vector;
                    uint32_t top;
                    LOAD(a,v);LOAD(a + 1,top);v |= top << 8;USE(5);
                    if (s->madl) {
                        if (s->adl) { PUSHL(WHERE >> 16);PUSHL(WHERE >> 8);PUSHL(WHERE);PUSHL(3); }
                        else { PUSHL(WHERE >> 8);PUSHL(WHERE);PUSHL(2);s->adl = true; }
                    } else PUSHW(WHERE);
                    SETPC(v);redo = true;goto look;
                }
                if (s->lines & EZ_LINE_BREAK) {                                     // One instruction at a time
                    if (LEFT <= 0) goto finished;
                    if ((WHERE == s->breakAddress[0] || WHERE == s->breakAddress[1]) && LEFT != cycles) { s->breakHit = true;goto finished; }
                    HOLD(1);
                }
            }
            if (LEFT <= 0) goto finished;
            if (s->halted) { end = at;kept = 0;goto finished; }
        }

        FETCH(op);
        goto *jumps[op];
        {
            // ---- 00 to 3F
            OP(00) DONE
            OP(01) IMMEDIATE(v);R(EZ_BC) = v;DONE
            OP(11) IMMEDIATE(v);R(EZ_DE) = v;DONE
            OP(21) IMMEDIATE(v);R(EZ_HL) = v;DONE
            OP(31) IMMEDIATE(v);STACK = v & mask;DONE
            OP(02) STORE(ADDRESS(R(EZ_BC)),RA);DONE
            OP(12) STORE(ADDRESS(R(EZ_DE)),RA);DONE
            OP(0A) LOAD(ADDRESS(R(EZ_BC)),RA);DONE
            OP(1A) LOAD(ADDRESS(R(EZ_DE)),RA);DONE
            OP(22) IMMEDIATE(a);STOREW(ADDRESS(a),R(EZ_HL));DONE
            OP(2A) IMMEDIATE(a);LOADW(ADDRESS(a),v);R(EZ_HL) = v;DONE
            OP(32) IMMEDIATE(a);STORE(ADDRESS(a),RA);DONE
            OP(3A) IMMEDIATE(a);LOAD(ADDRESS(a),RA);DONE
            #define WORDS(h,reg) OP(h##3) reg = (reg + 1) & mask;DONE    OP(h##B) reg = (reg - 1) & mask;DONE \
                                 OP(h##9) ADDW(R(EZ_HL),reg);DONE
            WORDS(0,R(EZ_BC)) WORDS(1,R(EZ_DE)) WORDS(2,R(EZ_HL)) WORDS(3,STACK)
            #define BYTES(up,down,to,reg) OP(up) INC8(reg);DONE     OP(down) DEC8(reg);DONE     OP(to) FETCH(reg);DONE
            BYTES(04,05,06,RB) BYTES(0C,0D,0E,RC) BYTES(14,15,16,RD) BYTES(1C,1D,1E,RE) BYTES(24,25,26,RH) BYTES(2C,2D,2E,RL) BYTES(3C,3D,3E,RA)
            OP(34) { uint8_t m;a = ADDRESS(R(EZ_HL));LOAD(a,m);INC8(m);STORE(a,m);USE(1);DONE }
            OP(35) { uint8_t m;a = ADDRESS(R(EZ_HL));LOAD(a,m);DEC8(m);STORE(a,m);USE(1);DONE }
            OP(36) FETCH(v);STORE(ADDRESS(R(EZ_HL)),v);DONE
            #define KEEP (RF & (EZ_FS | EZ_FZ | EZ_FP))
            OP(07) { const uint8_t c = RA >> 7;RA = (RA << 1) | c;RF = KEEP | c;DONE }
            OP(0F) { const uint8_t c = RA & 1;RA = (RA >> 1) | (c << 7);RF = KEEP | c;DONE }
            OP(17) { const uint8_t c = RA >> 7;RA = (RA << 1) | (RF & EZ_FC);RF = KEEP | c;DONE }
            OP(1F) { const uint8_t c = RA & 1;RA = (RA >> 1) | (RF << 7);RF = KEEP | c;DONE }
            OP(08) { uint8_t t = RA;RA = s->a2;s->a2 = t;t = RF;RF = s->f2;s->f2 = t;DONE }
            OP(10) FETCH(v);if (--RB != 0) { USE(2);RELATIVE(v); } DONE
            OP(18) FETCH(v);USE(1);RELATIVE(v);DONE
            #define JR(o,c) OP(o) FETCH(v);if (c) { USE(2);RELATIVE(v); } DONE
            JR(20,!(RF & EZ_FZ)) JR(28,RF & EZ_FZ) JR(30,!(RF & EZ_FC)) JR(38,RF & EZ_FC)
            OP(27) {                                                            // DAA
                const uint8_t lo = RA & 15;
                const bool six = (RF & EZ_FH) || lo > 9,sixty = (RF & EZ_FC) || RA > 0x99;
                const uint8_t by = (six ? 6 : 0) + (sixty ? 0x60 : 0);
                const uint8_t half = (RF & EZ_FN) ? ((RF & EZ_FH) && lo < 6) : lo > 9;
                RA = (RF & EZ_FN) ? RA - by : RA + by;
                RF = ez80Parity[RA] | (RF & EZ_FN) | (half ? EZ_FH : 0) | (sixty ? EZ_FC : 0);
                DONE
            }
            OP(2F) RA = ~RA;RF |= EZ_FH | EZ_FN;DONE
            OP(37) RF = KEEP | EZ_FC;DONE
            OP(3F) RF = KEEP | ((RF & EZ_FC) ? EZ_FH : EZ_FC);DONE
            // ---- 40 to 7F. Four of them are the suffixes.
            OP(40) prefix = 0;goto suffix;
            OP(49) prefix = 1;goto suffix;
            OP(52) prefix = 2;goto suffix;
            OP(5B) prefix = 3;
suffix:         isLong = prefix & 1;immLong = prefix >> 1;
                mask = isLong ? 0xFFFFFF : 0xFFFF;base = isLong ? 0 : (uint32_t)s->mbase << 16;
                FETCH(op);
                HOLD(0);                                                            // Look, when it is done
                goto *jumps[op];
            #define TO(o0,o1,o2,o3,o4,o5,o6,o7,reg,own) OP(o0) if (own != 0) reg = RB;DONE   OP(o1) if (own != 1) reg = RC;DONE \
                                  OP(o2) if (own != 2) reg = RD;DONE   OP(o3) if (own != 3) reg = RE;DONE \
                                  OP(o4) if (own != 4) reg = RH;DONE   OP(o5) if (own != 5) reg = RL;DONE \
                                  OP(o6) LOAD(ADDRESS(R(EZ_HL)),reg);DONE   OP(o7) if (own != 7) reg = RA;DONE
            OP(41) RB = RC;DONE   OP(42) RB = RD;DONE   OP(43) RB = RE;DONE   OP(44) RB = RH;DONE
            OP(45) RB = RL;DONE   OP(46) LOAD(ADDRESS(R(EZ_HL)),RB);DONE    OP(47) RB = RA;DONE
            OP(48) RC = RB;DONE   OP(4A) RC = RD;DONE   OP(4B) RC = RE;DONE   OP(4C) RC = RH;DONE
            OP(4D) RC = RL;DONE   OP(4E) LOAD(ADDRESS(R(EZ_HL)),RC);DONE    OP(4F) RC = RA;DONE
            OP(50) RD = RB;DONE   OP(51) RD = RC;DONE   OP(53) RD = RE;DONE   OP(54) RD = RH;DONE
            OP(55) RD = RL;DONE   OP(56) LOAD(ADDRESS(R(EZ_HL)),RD);DONE    OP(57) RD = RA;DONE
            OP(58) RE = RB;DONE   OP(59) RE = RC;DONE   OP(5A) RE = RD;DONE   OP(5C) RE = RH;DONE
            OP(5D) RE = RL;DONE   OP(5E) LOAD(ADDRESS(R(EZ_HL)),RE);DONE    OP(5F) RE = RA;DONE
            TO(60,61,62,63,64,65,66,67,RH,4) TO(68,69,6A,6B,6C,6D,6E,6F,RL,5) TO(78,79,7A,7B,7C,7D,7E,7F,RA,7)
            #define PUT(n,reg) OP(7##n) STORE(ADDRESS(R(EZ_HL)),reg);DONE
            PUT(0,RB) PUT(1,RC) PUT(2,RD) PUT(3,RE) PUT(4,RH) PUT(5,RL) PUT(7,RA)
            OP(76) s->halted = true;SOON();DONE
            // ---- 80 to BF
            #define SUMS(o0,o1,o2,o3,o4,o5,o6,o7,byte,o) OP(o0) ALU(o,RB);DONE   OP(o1) ALU(o,RC);DONE   OP(o2) ALU(o,RD);DONE   OP(o3) ALU(o,RE);DONE \
                              OP(o4) ALU(o,RH);DONE   OP(o5) ALU(o,RL);DONE   OP(o7) ALU(o,RA);DONE \
                              OP(o6) LOAD(ADDRESS(R(EZ_HL)),v);ALU(o,v);DONE   OP(byte) FETCH(v);ALU(o,v);DONE
            SUMS(80,81,82,83,84,85,86,87,C6,0)
            SUMS(88,89,8A,8B,8C,8D,8E,8F,CE,1)
            SUMS(90,91,92,93,94,95,96,97,D6,2)
            SUMS(98,99,9A,9B,9C,9D,9E,9F,DE,3)
            SUMS(A0,A1,A2,A3,A4,A5,A6,A7,E6,4)
            SUMS(A8,A9,AA,AB,AC,AD,AE,AF,EE,5)
            SUMS(B0,B1,B2,B3,B4,B5,B6,B7,F6,6)
            SUMS(B8,B9,BA,BB,BC,BD,BE,BF,FE,7)
            // ---- C0 to FF
            #define IF_RET(n,c) OP(n) if (CC(c)) goto return_;USE(1);DONE
            IF_RET(C0,0) IF_RET(C8,1) IF_RET(D0,2) IF_RET(D8,3) IF_RET(E0,4) IF_RET(E8,5) IF_RET(F0,6) IF_RET(F8,7)
            OP(C9)
return_:        USE(2);
                if (prefix <= 0 || prefix == 2) { POPW(v);SETPC(v);DONE }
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
                DONE
            #define STACKED(h,reg) OP(h##1) POPW(v);reg = v;DONE    OP(h##5) PUSHW(reg);DONE
            STACKED(C,R(EZ_BC)) STACKED(D,R(EZ_DE)) STACKED(E,R(EZ_HL))
            OP(F1) POPW(v);RF = v;RA = v >> 8;DONE
            OP(F5) PUSHW((RA << 8) | RF);DONE
            #define IF_JUMP(n,c) OP(n) IMMEDIATE(a);if (CC(c)) goto jump;DONE
            IF_JUMP(C2,0) IF_JUMP(CA,1) IF_JUMP(D2,2) IF_JUMP(DA,3) IF_JUMP(E2,4) IF_JUMP(EA,5) IF_JUMP(F2,6) IF_JUMP(FA,7)
            OP(C3)
                IMMEDIATE(a);
jump:           USE(1);
                if (prefix >= 0) { if (prefix == 3) s->adl = true; else if (prefix == 0) s->adl = false;JUMPED(); }
                SETPC(a);
                DONE
            #define IF_CALL(n,c) OP(n) IMMEDIATE(a);if (CC(c)) goto call;DONE
            IF_CALL(C4,0) IF_CALL(CC,1) IF_CALL(D4,2) IF_CALL(DC,3) IF_CALL(E4,4) IF_CALL(EC,5) IF_CALL(F4,6) IF_CALL(FC,7)
            OP(CD)
                IMMEDIATE(a);
call:           if (prefix < 0) { PUSHW(WHERE);SETPC(a);DONE }
                if (s->adl) {
                    if (prefix < 2) { PUSHS(WHERE >> 8);PUSHS(WHERE);PUSHL(WHERE >> 16);PUSHL(3);s->adl = false; }
                    else { PUSHL(WHERE >> 16);PUSHL(WHERE >> 8);PUSHL(WHERE);if (prefix == 3) PUSHL(3); }
                } else if (prefix >= 2) { PUSHL(WHERE >> 8);PUSHL(WHERE);PUSHL(2);s->adl = true; }
                else if (prefix == 0) { PUSHS(WHERE >> 8);PUSHS(WHERE);PUSHL(2); }
                else { PUSHL(WHERE >> 8);PUSHL(WHERE); }
                SETPC(a);JUMPED();
                DONE
            OP(C7) OP(CF) OP(D7) OP(DF) OP(E7) OP(EF) OP(F7) OP(FF)
                a = op & 0x38;
                if (prefix < 0) { PUSHW(WHERE);SETPC(a);DONE }
                if (s->adl) {
                    if (prefix == 2) { PUSHS(WHERE >> 8);PUSHS(WHERE);PUSHL(WHERE >> 16);PUSHL(3);s->adl = false; }
                    else if (prefix != 0) { PUSHL(WHERE >> 16);PUSHL(WHERE >> 8);PUSHL(WHERE);PUSHL(3); }
                    else DONE
                } else if (prefix & 1) { PUSHL(WHERE >> 8);PUSHL(WHERE);PUSHL(2);s->adl = true; }
                else { PUSHS(WHERE >> 8);PUSHS(WHERE);PUSHL(2); }
                SETPC(a);JUMPED();
                DONE
            OP(D9) for (int i = 0;i < 3;i++) { v = R(i);R(i) = s->alternate[i];s->alternate[i] = v; } DONE
            OP(E9) a = ADDRESS(R(EZ_HL));
jumpTo:         USE(1);
                if (prefix >= 0) { s->adl = isLong;JUMPED(); }
                GOTO(a);
                DONE
            OP(F9) STACK = R(EZ_HL) & mask;DONE
            OP(EB) v = R(EZ_HL) & mask;R(EZ_HL) = R(EZ_DE) & mask;R(EZ_DE) = v;DONE
            OP(E3) a = ADDRESS(STACK);LOADW(a,v);STOREW(a,R(EZ_HL));R(EZ_HL) = isLong ? v : (R(EZ_HL) & 0xFF0000) | v;DONE
            OP(F3) s->iff1 = s->iff2 = false;DONE
            OP(FB) s->iff1 = s->iff2 = true;s->afterEI = true;SOON();DONE
            #define PORTS() { ezLimit = cycles;ezLeft = LEFT + kept; }
            #define IN(p,to) { PORTS();to = EZ80_IN(p);USE(1);SOON(); }
            #define OUT(p,d) { PORTS();EZ80_OUT((p),(d));USE(1);SOON(); }
            OP(D3) FETCH(v);OUT((RA << 8) | v,RA);DONE
            OP(DB) FETCH(v);IN((RA << 8) | v,RA);DONE

            // ---- CB : bits
            OP(CB) {
                FETCH(op);
                uint8_t m;
                if ((op & 7) == 6) { a = ADDRESS(R(EZ_HL));goto bitsInMemory; }
                #define SHIFT(n) case n: *to = _EZRotate(n,*to,&RF);break;
                uint8_t * const to = (uint8_t *)s + where[op & 7];
                s->a = RA;                                                          // where[7]
                switch (op >> 3) {
                    SHIFT(0) SHIFT(1) SHIFT(2) SHIFT(3) SHIFT(4) SHIFT(5) SHIFT(7)
                    case 6: goto trap;
                    default:
                        m = 1 << ((op >> 3) & 7);
                        if (op < 0x80) { m &= *to;RF = (RF & EZ_FC) | EZ_FH | (m == 0 ? EZ_FZ | EZ_FP : m & EZ_FS); }
                        else if (op < 0xC0) *to &= ~m; else *to |= m;
                        break;
                }
                RA = s->a;
                DONE
bitsInMemory:   if (op == 0x36) goto trap;
                LOAD(a,m);USE(1);
                if (op >= 0x40 && op < 0x80) { m &= 1 << ((op >> 3) & 7);RF = (RF & EZ_FC) | EZ_FH | (m == 0 ? EZ_FZ | EZ_FP : m & EZ_FS);DONE }
                if (op < 0x40) m = _EZRotate((op >> 3) & 7,m,&RF);
                else if (op < 0xC0) m &= ~(1 << ((op >> 3) & 7)); else m |= 1 << ((op >> 3) & 7);
                STORE(a,m);
                DONE
            }

            // ---- DD and FD : IX and IY
            OP(DD) OP(FD) {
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
                        if ((op & 7) != 6 || op == 0x36) { RELATIVE(-1);goto trap; }
                        goto bitsInMemory2;
                    default: goto trap;
                }
                DONE
            }
bitsInMemory2: {
                uint8_t m;
                LOAD(a,m);
                if (op >= 0x40 && op < 0x80) { USE(1);m &= 1 << ((op >> 3) & 7);RF = (RF & EZ_FC) | EZ_FH | (m == 0 ? EZ_FZ | EZ_FP : m & EZ_FS);DONE }
                if (op < 0x40) { USE(1);m = _EZRotate((op >> 3) & 7,m,&RF); }
                else if (op < 0xC0) m &= ~(1 << ((op >> 3) & 7)); else m |= 1 << ((op >> 3) & 7);
                STORE(a,m);
                DONE
            }

            // ---- ED
            OP(ED) {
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
                    case 0x5F: m = (s->rTop & 0x80) | ((s->totalCycles + cycles - LEFT - kept) & 0x7F); // Near enough. Programs only want a number.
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
                        } while (LEFT + kept > 0 && s->lines == 0);
                        RELATIVE((prefix >= 0) ? -3 : -2);
moved:                  RF = (RF & (EZ_FS | EZ_FZ | EZ_FC)) | (R(EZ_BC) != 0 ? EZ_FP : 0);
                        break;
                    }
                    case 0xA1: case 0xA9: case 0xB1: case 0xB9: {                   // CPI and so on
                        const int by = (op & 8) ? -1 : 1;
                        LOAD(ADDRESS(R(EZ_HL)),m);USE(1);
                        const uint8_t t = RA - m,c = RF & EZ_FC;
                        STEP(R(EZ_HL),by);STEP(R(EZ_BC),-1);
                        RF = SZ(t) | ((RA ^ m ^ t) & EZ_FH) | (R(EZ_BC) != 0 ? EZ_FP : 0) | EZ_FN | c;
                        if (op >= 0xB0 && R(EZ_BC) != 0 && t != 0) { RELATIVE((prefix >= 0) ? -3 : -2);USE(-1); }
                        break;
                    }
                    #define NFLAG(z) RF = (RF & ~(EZ_FZ | EZ_FN)) | ((z) ? EZ_FZ : 0) | ((m & 0x80) ? EZ_FN : 0)
                    #define AGAIN(c) if (c) RELATIVE((prefix >= 0) ? -3 : -2)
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
                DONE
            }
trap:       RELATIVE(-1);                                                           // Not an instruction : it goes to 0. The bad byte's address is kept.
            prefix = -1;isLong = s->adl;mask = isLong ? 0xFFFFFF : 0xFFFF;base = isLong ? 0 : (uint32_t)s->mbase << 16;
            PUSHW(WHERE);
            if (s->madl) PUSHL(2 + s->adl);
            SETPC(0);JUMPED();
            DONE
        }
    }
finished:
    s->pc = WHERE;s->a = RA;s->f = RF;
    s->totalCycles += cycles - LEFT - kept;
    return cycles - LEFT - kept;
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
#undef OP
#undef LEFT
#undef USE
#undef WHERE
#undef GOTO
#undef HOLD
#undef DONE
#undef ROW
