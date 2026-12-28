// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_rom.c
//      Purpose :   MOS, the Agon's operating system
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Version 3.0.2 is in this program (firmware/MOS.bin, MIT licence). Its FatFs, which would read a card's sectors, has the start
//      of each function changed, so that agon_files.c does it with a folder instead. Its number goes to a port that isn't used :
//
//              ld a,n ; out0 (10h),a ; ret
//
//      Another one can be on the storage, and then the card has to be an image.
//

#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "storage_module.h"
#include "agon_module.h"
#include "agon_local.h"

#ifdef _WIN32
#define SECTION ".section .rdata,\"dr\"\n"
#else
#define SECTION ".section .rodata\n"
#endif
__asm__(SECTION ".global agonMOS\n.global agonMOSEnd\n.balign 4\nagonMOS:\n.incbin \"" MOS_FILE "\"\nagonMOSEnd:\n.byte 0\n.balign 4\n.text\n");
extern const uint8_t agonMOS[],agonMOSEnd[];
__asm__(SECTION ".global agonBASIC\n.global agonBASICEnd\n.balign 4\nagonBASIC:\n.incbin \"" BASIC_FILE "\"\nagonBASICEnd:\n.byte 0\n.balign 4\n.text\n");
extern const uint8_t agonBASIC[],agonBASICEnd[];

const uint8_t *ROMGetBASIC(int *size) { *size = agonBASICEnd - agonBASIC;return agonBASIC; }

static const struct { uint32_t address;uint8_t function; } functions[] = {          // From MOS.map
    { 0xE5E4,FF_MOUNT },{ 0xE674,FF_OPEN },{ 0xEB3F,FF_READ },{ 0xEEEC,FF_WRITE },{ 0xF3EC,FF_SYNC },{ 0xF4FD,FF_CLOSE },{ 0xF57F,FF_CHDIR },
    { 0xF637,FF_GETCWD },{ 0xF8CF,FF_LSEEK },{ 0xFD0C,FF_OPENDIR },{ 0xFE0E,FF_CLOSEDIR },{ 0xFE42,FF_READDIR },{ 0xFFAB,FF_STAT },
    { 0x10037,FF_GETFREE },{ 0x102C2,FF_TRUNCATE },{ 0x1045F,FF_UNLINK },{ 0x10634,FF_MKDIR },{ 0x10898,FF_RENAME },{ 0x10B50,FF_GETLABEL },
    { 0x10D10,FF_SETLABEL }
};

static bool isPatched = false;
bool ROMIsPatched(void) { return isPatched; }

bool ROMLoad(uint8_t *to) {
    static char names[2][32] = { ROM_DIRECTORY "/agon-light/MOS.bin",ROM_DIRECTORY "/agon-light/mos.bin" };
    const int own = agonMOSEnd - agonMOS;
    int size = 0;
    memset(to,0xFF,MCH_ROM_SIZE);
    for (int i = 0;i < 2 && size <= 0;i++) {
        const int32_t h = STGIsAvailable() ? FSOpenMode(names[i],FSMODE_READ) : -1;
        if (h >= 0) { size = FSRead(h,to,MCH_ROM_SIZE);FSClose(h); }
    }
    if (size <= 0) { memcpy(to,agonMOS,own);size = own; }
    isPatched = CRDWhere()[0] == '\0' && size == own && memcmp(to,agonMOS,own) == 0;
    for (int i = 0;isPatched && i < (int)(sizeof(functions) / sizeof(functions[0]));i++) {
        const uint8_t code[] = { 0x3E,functions[i].function,0xED,0x39,FF_PORT,0xC9 };
        memcpy(to + functions[i].address,code,sizeof(code));
    }
    return true;
}
