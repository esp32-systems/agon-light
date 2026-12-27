// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_card.c
//      Purpose :   An SD card with an image in it, on the processor's SPI
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It is an SDHC card : its addresses are sectors. Commands are six bytes, and what is sent back follows. Only what reading and
//      writing single sectors need is here, with the start of a run of them (18 and 12).
//

#include <stdarg.h>
#include <string.h>
#include "common_module.h"
#include "storage_module.h"
#include "agon_module.h"

#define SECTOR          (512)
#define SECTORS_KEPT    (4096 / SECTOR)

enum { IDLE,WRITE_TOKEN,WRITE_DATA };

static char where[FS_MAXFILENAMESIZE + 1] = "";
static int32_t file = -1;
static bool canWrite = false,isReady = false,isApplication = false,isRun = false;
static uint32_t sectors = 0,sector = 0;
static uint8_t command[6],answer[SECTOR + 24],data[SECTOR + 2];
static int commandAt = 0,answerAt = 0,answerSize = 0,dataAt = 0,state = IDLE;

const char *CRDWhere(void) { return where; }
void CRDSave(void) { if (file >= 0 && canWrite) FSSync(file); }

bool CRDInsert(const char *name) {
    char path[FS_MAXFILENAMESIZE + 1];
    snprintf(path,sizeof(path),"%s",name);                                          // (It may be "where".)
    int32_t h = -1;
    bool writes = true;
    if (path[0] != '\0') {
        h = STGIsAvailable() ? FSOpenMode(path,FSMODE_READ | FSMODE_WRITE) : -1;
        if (h < 0) { writes = false;h = STGIsAvailable() ? FSOpenMode(path,FSMODE_READ) : -1; }
        if (h < 0) return false;
        FSFastSeek(h);
    }
    if (file >= 0) FSClose(file);
    file = h;canWrite = writes;sectors = (h >= 0) ? FSSize(h) / SECTOR : 0;
    strcpy(where,path);
    CRDReset();
    return true;
}

void CRDReset(void) { isReady = isApplication = isRun = false;commandAt = answerAt = answerSize = 0;state = IDLE; }

static void _Say(int size,...) {
    va_list list;
    va_start(list,size);
    for (int i = 0;i < size;i++) answer[answerSize++] = va_arg(list,int);
    va_end(list);
}

static void _SendSector(uint32_t n) {
    uint8_t *to = answer + answerSize + 2;
    STGLoading();
    if (n >= sectors || FSSeek(file,n * SECTOR) < 0 || FSRead(file,to,SECTOR) != SECTOR) { _Say(1,0x08);return; }
    _Say(2,0xFF,0xFE);
    answerSize += SECTOR;
    _Say(2,0xFF,0xFF);                                                              // Its CRC isn't looked at.
}

static void _Command(void) {
    const int n = command[0] & 0x3F;
    const uint32_t value = ((uint32_t)command[1] << 24) | (command[2] << 16) | (command[3] << 8) | command[4];
    const bool wasApplication = isApplication;
    isApplication = false;
    answerAt = answerSize = 0;
    _Say(1,0xFF);
    switch (n) {
        case 0: isReady = isRun = false;_Say(1,0x01);break;
        case 8: _Say(5,isReady ? 0 : 1,0,0,1,command[4]);break;
        case 9: {                                                                   // What it is
            const uint32_t size = sectors / 1024 - 1;
            _Say(3,0,0xFF,0xFE);
            _Say(16,0x40,0x0E,0,0x32,0x5B,0x59,0,(int)(size >> 16) & 0x3F,(int)(size >> 8) & 0xFF,(int)size & 0xFF,0x7F,0x80,0x0A,0x40,0,1);
            _Say(2,0xFF,0xFF);
            break;
        }
        case 12: isRun = false;_Say(2,0xFF,0);break;
        case 13: _Say(2,0,0);break;
        case 17: _Say(1,0);_SendSector(value);break;
        case 18: _Say(1,0);isRun = true;sector = value;_SendSector(sector++);break;
        case 24: if (value >= sectors || !canWrite) _Say(1,0x20); else { _Say(1,0);sector = value;state = WRITE_TOKEN; }break;
        case 41: if (wasApplication) isReady = true;_Say(1,wasApplication ? 0 : 4);break;
        case 55: isApplication = true;_Say(1,isReady ? 0 : 1);break;
        case 58: _Say(5,isReady ? 0 : 1,0xC0,0xFF,0x80,0);break;
        case 16: case 59: _Say(1,isReady ? 0 : 1);break;
        default: _Say(1,4);break;
    }
}

uint8_t CRDExchange(uint8_t b,bool isSelected) {
    if (!isSelected || file < 0) { commandAt = 0;answerAt = answerSize = 0;isRun = false;if (!isSelected) state = IDLE;return 0xFF; }
    uint8_t back = 0xFF;
    if (answerAt < answerSize) {
        back = answer[answerAt++];
        if (answerAt == answerSize && isRun) { answerAt = answerSize = 0;_SendSector(sector++); }
    }
    if (state == WRITE_TOKEN && b == 0xFE) { state = WRITE_DATA;dataAt = 0;return back; }
    if (state == WRITE_DATA) {
        data[dataAt++] = b;
        if (dataAt < SECTOR + 2) return back;
        state = IDLE;answerAt = answerSize = 0;
        STGLoading();
        const bool ok = FSSeek(file,sector * SECTOR) >= 0 && FSWrite(file,data,SECTOR) == SECTOR;
        _Say(3,ok ? 0x05 : 0x0D,0,0xFF);
        return back;
    }
    if (commandAt == 0 && (b & 0xC0) != 0x40) return back;
    command[commandAt++] = b;
    if (commandAt == 6) { commandAt = 0;_Command(); }
    return back;
}
