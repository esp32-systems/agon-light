// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ez80_disassemble.c
//      Purpose :   The eZ80's instructions, as text
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      From the eZ80 CPU User Manual (UM0077). It is the Z80's, with more in the ED page, 24 bit pairs in the DD and FD pages, and four
//      prefixes that change how long things are for one instruction.
//

#include <stdio.h>
#include <string.h>
#include "ez80.h"

typedef struct { uint32_t at,start;uint8_t (*read)(uint32_t);bool isLong;char *to; } READER;

static uint8_t _Byte(READER *r) {
    const uint32_t a = r->at;
    r->at = (r->isLong || (a & 0xFFFF) != 0xFFFF) ? (a + 1) & 0xFFFFFF : a & 0xFF0000;
    return r->read(a);
}

static const char *const r8[] = { "b","c","d","e","h","l","(hl)","a" };
static const char *const pairs[] = { "bc","de","hl","sp" };
static const char *const conditions[] = { "nz","z","nc","c","po","pe","p","m" };
static const char *const sums[] = { "add a,","adc a,","sub ","sbc a,","and ","xor ","or ","cp " };

static void _Indexed(READER *r,const char *x,char *to) {
    const int d = (int8_t)_Byte(r);
    sprintf(to,"(%s%c$%02x)",x,(d < 0) ? '-' : '+',(d < 0) ? -d : d);
}

static void _Word(READER *r,bool isLong,char *to) {
    uint32_t v = _Byte(r);
    v |= _Byte(r) << 8;
    if (isLong) v |= (uint32_t)_Byte(r) << 16;
    sprintf(to,isLong ? "$%06x" : "$%04x",(unsigned)v);
}

/**
 * @brief      One of the eight registers. With a DD or FD prefix, h and l are halves of ix or iy, and (hl) is (ix+d).
 */
static const char *_Register(READER *r,int n,const char *x,bool hasIndirect,char *buffer) {
    if (x == NULL || n < 4 || n == 7) return r8[n];
    if (n == 6) _Indexed(r,x,buffer);
    else if (hasIndirect) return r8[n];                                             // ld h,(ix+d) is the real h.
    else sprintf(buffer,"%s%c",x,r8[n][0]);
    return buffer;
}

static void _CB(READER *r,const char *x) {
    static const char *const shifts[] = { "rlc","rrc","rl","rr","sla","sra","?","srl" };
    static const char *const bits[] = { "","bit","res","set" };
    char where[16] = "";
    if (x != NULL) _Indexed(r,x,where);
    const uint8_t op = _Byte(r);
    const char *name = (x != NULL) ? where : r8[op & 7];
    if (op < 0x40) sprintf(r->to,"%s %s",shifts[op >> 3],name); else sprintf(r->to,"%s %d,%s",bits[op >> 6],(op >> 3) & 7,name);
}

static bool _ED(READER *r,bool immediate) {
    static const char *const starts[] = { "ld","cp","in","ot" };
    const uint8_t op = _Byte(r);
    char text[16];
    const int y = (op >> 3) & 7;
    if (op < 0x40) {
        switch (op & 7) {
            case 0: if (y == 6) break;sprintf(r->to,"in0 %s,($%02x)",r8[y],_Byte(r));return true;
            case 1: if (y == 6) { sprintf(r->to,"ld iy,(hl)");return true; }
                    sprintf(r->to,"out0 ($%02x),%s",_Byte(r),r8[y]);return true;
            case 2: case 3:
                if (y & 1) break;
                _Indexed(r,(op & 1) ? "iy" : "ix",text);
                text[strlen(text) - 1] = '\0';
                sprintf(r->to,"lea %s,%s",(y == 6) ? ((op & 1) ? "iy" : "ix") : pairs[y >> 1],text + 1);
                return true;
            case 4: sprintf(r->to,"tst a,%s",r8[y]);return true;
            case 6: if (op != 0x3E) break;sprintf(r->to,"ld (hl),iy");return true;
            case 7: sprintf(r->to,(y & 1) ? "ld (hl),%s" : "ld %s,(hl)",(y >> 1) == 3 ? "ix" : pairs[y >> 1]);return true;
        }
        return false;
    }
    if (op < 0x80) {
        static const struct { uint8_t op;const char *text; } others[] = {
            { 0x44,"neg" },{ 0x45,"retn" },{ 0x46,"im 0" },{ 0x47,"ld i,a" },{ 0x4D,"reti" },{ 0x4F,"ld r,a" },{ 0x56,"im 1" },{ 0x57,"ld a,i" },
            { 0x5E,"im 2" },{ 0x5F,"ld a,r" },{ 0x67,"rrd" },{ 0x6D,"ld mb,a" },{ 0x6E,"ld a,mb" },{ 0x6F,"rld" },{ 0x76,"slp" },
            { 0x7D,"stmix" },{ 0x7E,"rsmix" }
        };
        for (unsigned i = 0;i < sizeof(others) / sizeof(others[0]);i++) if (others[i].op == op) { strcpy(r->to,others[i].text);return true; }
        switch (op & 7) {
            case 0: if (y == 6) break;sprintf(r->to,"in %s,(bc)",r8[y]);return true;
            case 1: if (y == 6) break;sprintf(r->to,"out (bc),%s",r8[y]);return true;
            case 2: sprintf(r->to,"%s hl,%s",(y & 1) ? "adc" : "sbc",pairs[y >> 1]);return true;
            case 3: _Word(r,immediate,text);
                    if (y & 1) sprintf(r->to,"ld %s,(%s)",pairs[y >> 1],text); else sprintf(r->to,"ld (%s),%s",text,pairs[y >> 1]);
                    return true;
            case 4: if (y & 1) { sprintf(r->to,"mlt %s",pairs[y >> 1]);return true; }
                    if (op == 0x64) { sprintf(r->to,"tst a,$%02x",_Byte(r));return true; }
                    if (op == 0x74) { sprintf(r->to,"tstio $%02x",_Byte(r));return true; }
                    break;
        }
        if (op == 0x54 || op == 0x55 || op == 0x65 || op == 0x66) {
            _Indexed(r,(op == 0x54 || op == 0x66) ? "iy" : "ix",text);
            text[strlen(text) - 1] = '\0';
            sprintf(r->to,(op < 0x60) ? "lea %s,%s" : "%spea %s",(op == 0x54) ? "ix" : (op == 0x55) ? "iy" : "",text + 1);
            return true;
        }
        return false;
    }
    if (op == 0xC7 || op == 0xD7) { strcpy(r->to,(op == 0xC7) ? "ld i,hl" : "ld hl,i");return true; }
    static const struct { uint8_t op;const char *text; } blocks[] = {
        { 0x82,"inim" },{ 0x83,"otim" },{ 0x84,"ini2" },{ 0x8A,"indm" },{ 0x8B,"otdm" },{ 0x8C,"ind2" },{ 0x92,"inimr" },{ 0x93,"otimr" },
        { 0x94,"ini2r" },{ 0x9A,"indmr" },{ 0x9B,"otdmr" },{ 0x9C,"ind2r" },{ 0xA3,"outi" },{ 0xA4,"outi2" },{ 0xAB,"outd" },{ 0xAC,"outd2" },
        { 0xB4,"oti2r" },{ 0xBC,"otd2r" },{ 0xC2,"inirx" },{ 0xC3,"otirx" },{ 0xCA,"indrx" },{ 0xCB,"otdrx" }
    };
    for (unsigned i = 0;i < sizeof(blocks) / sizeof(blocks[0]);i++) if (blocks[i].op == op) { strcpy(r->to,blocks[i].text);return true; }
    if (op >= 0xA0 && op < 0xC0 && (op & 7) < 4) { sprintf(r->to,"%s%c%s",starts[op & 3],(y & 1) ? 'd' : 'i',(y & 2) ? "r" : "");return true; }
    return false;
}

static bool _Main(READER *r,uint8_t op,const char *x,bool immediate) {
    static const char *const others[] = { "rlca","rrca","rla","rra","daa","cpl","scf","ccf" };
    char text[16],text2[16];
    const int y = (op >> 3) & 7,z = op & 7;
    const char *hl = x ? x : "hl";
    #define PAIR(n)     (((n) == 2) ? hl : pairs[n])
    #define SAY(...)    { sprintf(r->to,__VA_ARGS__);return true; }
    if (x != NULL) {
        const char *other = (x[1] == 'x') ? "iy" : "ix";
        if (z == 7 && op < 0x40) {                                                  // Whole pairs, at (ix+d)
            _Indexed(r,x,text);
            const char *p = ((y >> 1) == 3) ? x : pairs[y >> 1];
            if (y & 1) SAY("ld %s,%s",text,p) else SAY("ld %s,%s",p,text)
        }
        if (op == 0x31) { _Indexed(r,x,text);SAY("ld %s,%s",other,text) }
        if (op == 0x3E) { _Indexed(r,x,text);SAY("ld %s,%s",text,other) }
    }
    if (op < 0x40) switch (z) {
        case 0:
            if (y == 0) SAY("nop")
            if (y == 1) SAY("ex af,af'")
            else {
                const int d = (int8_t)_Byte(r);
                const uint32_t to = r->isLong ? (r->at + d) & 0xFFFFFF : (r->at & 0xFF0000) | ((r->at + d) & 0xFFFF);
                sprintf(text,r->isLong ? "$%06x" : "$%04x",(unsigned)(r->isLong ? to : to & 0xFFFF));
                if (y == 2) SAY("djnz %s",text)
                if (y == 3) SAY("jr %s",text)
                SAY("jr %s,%s",conditions[y - 4],text)
            }
        case 1: if (y & 1) SAY("add %s,%s",hl,PAIR(y >> 1)) _Word(r,immediate,text);SAY("ld %s,%s",PAIR(y >> 1),text)
        case 2:
            if (y < 4) { if (y & 1) SAY("ld a,(%s)",pairs[y >> 1]) SAY("ld (%s),a",pairs[y >> 1]) }
            _Word(r,immediate,text);
            { const char *what = (y < 6) ? hl : "a";if (y & 1) SAY("ld %s,(%s)",what,text) SAY("ld (%s),%s",text,what) }
        case 3: SAY("%s %s",(y & 1) ? "dec" : "inc",PAIR(y >> 1))
        case 4: case 5: SAY("%s %s",(z == 4) ? "inc" : "dec",_Register(r,y,x,false,text))
        case 6: { const char *to = _Register(r,y,x,false,text);SAY("ld %s,$%02x",to,_Byte(r)) }
        case 7: SAY("%s",others[y])
    }
    if (op < 0x80) {
        if (op == 0x76) SAY("halt")
        const bool has = y == 6 || z == 6;
        const char *to = _Register(r,y,x,has,text),*from = _Register(r,z,x,has,text2);
        SAY("ld %s,%s",to,from)
    }
    if (op < 0xC0) SAY("%s%s",sums[y],_Register(r,z,x,false,text))
    switch (z) {
        case 0: SAY("ret %s",conditions[y])
        case 1:
            if (!(y & 1)) SAY("pop %s",(y == 6) ? "af" : PAIR(y >> 1))
            if (y == 1) SAY("ret")
            if (y == 3) SAY("exx")
            if (y == 5) SAY("jp (%s)",hl)
            SAY("ld sp,%s",hl)
        case 2: _Word(r,immediate,text);SAY("jp %s,%s",conditions[y],text)
        case 3:
            if (y == 0) { _Word(r,immediate,text);SAY("jp %s",text) }
            if (y == 2) SAY("out ($%02x),a",_Byte(r))
            if (y == 3) SAY("in a,($%02x)",_Byte(r))
            if (y == 4) SAY("ex (sp),%s",hl)
            if (y == 5) SAY("ex de,hl")
            SAY("%s",(y == 6) ? "di" : "ei")
        case 4: _Word(r,immediate,text);SAY("call %s,%s",conditions[y],text)
        case 5: if (y == 1) { _Word(r,immediate,text);SAY("call %s",text) } SAY("push %s",(y == 6) ? "af" : PAIR(y >> 1))
        case 6: SAY("%s$%02x",sums[y],_Byte(r))
        default: SAY("rst $%02x",y * 8)
    }
}

/**
 * @param[in]  adl     It is in the mode with 24 bit addresses
 * @param[out] buffer  At least 40 characters
 *
 * @return     Its length
 */
int EZ80Disassemble(uint32_t address,bool adl,uint8_t (*read)(uint32_t),char *buffer) {
    READER r = { address,address,read,adl,buffer };
    const char *x = NULL,*suffix = NULL;
    bool immediate = adl,ok = true;
    uint8_t op = _Byte(&r);
    switch (op) {
        case 0x40: suffix = ".sis";immediate = false;break;
        case 0x49: suffix = ".lis";immediate = false;break;
        case 0x52: suffix = ".sil";immediate = true;break;
        case 0x5B: suffix = ".lil";immediate = true;break;
    }
    if (suffix != NULL) op = _Byte(&r);
    if (op == 0xDD || op == 0xFD) { x = (op == 0xDD) ? "ix" : "iy";op = _Byte(&r); }
    if (op == 0xCB) _CB(&r,x);
    else if (op == 0xED && x == NULL) ok = _ED(&r,immediate);
    else ok = _Main(&r,op,x,immediate);
    if (!ok) strcpy(buffer,"?");
    if (suffix != NULL) {                                                           // After the name
        const int name = strcspn(buffer," ");
        memmove(buffer + name + 4,buffer + name,strlen(buffer + name) + 1);
        memcpy(buffer + name,suffix,4);
    }
    return (r.at - address) & 0xFFFF;
}
