// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      screen.c
//      Purpose :   eZ80 debugger screen, as a grid of characters.
//      Date :      24th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A grid of GRID_WIDTH x GRID_HEIGHT characters (5 x 7 font in 6 x 8 cells), which
//      platform.c shows. Columns are from 0, after a blank column on the left :
//
//          Rows 0-15, columns 0-21     Disassembly from the code address
//          Rows 0-7, columns 24-33     Registers : the pairs, both stacks, and A with MB
//          Rows 0-7, columns 35-37     Flags S Z H P N C, one a line, then ADL and if interrupts are on
//          Rows 9-11, columns 34-39    Interrupt, waiting, the breakpoint
//          Rows 8-15, columns 24-      The machine's lines, then cycles
//          Rows 17-24                  Memory from the data address
//

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "ez80.h"
#include "ez80_debugger.h"
#include "debugger_local.h"

#define CODE_LINES      (16)
#define MEMORY_LINES    (8)
#define MEMORY_WIDTH    (39)
#define LEFT_MARGIN     (1)

DBGCELL dbgGrid[GRID_HEIGHT][GRID_WIDTH];
uint8_t dbgRowShift[GRID_HEIGHT];
static DBGCELL work[GRID_HEIGHT][GRID_WIDTH];
static uint8_t workShift[GRID_HEIGHT];
const uint16_t dbgColours[5] = { 0x004,0x0F0,0x0FF,0xFF0,0xF00 };

static __attribute__((noinline)) void _Text(int col,int row,const char *text,int colour,int background) {
    for (col += LEFT_MARGIN;*text != '\0' && col < GRID_WIDTH - LEFT_MARGIN;text++,col++) {
        int c = (uint8_t)*text;
        if (c < 0x20 || c > 0x7F) c = '?';
        work[row][col].character = c;
        work[row][col].colours = (colour << 4) | background;
    }
}

static void _Hex(int col,int row,uint32_t value,int digits,int colour,int background) {
    char buffer[12];
    snprintf(buffer,sizeof(buffer),"%0*X",digits,(unsigned)value);
    _Text(col,row,buffer,colour,background);
}

/**
 * @brief      A line of the machine's own : names and values in turn, with a tab between each, "LN\t123\tBK\t4". They go under
 *             the registers, the names and values each in their own columns.
 *
 * @param[in]  row     Where
 * @param[in]  first   0, or 2 to start in the right hand pair of columns
 * @param[in]  end     The column to stop before
 */
static void _Fields(int row,int first,int end,const char *text) {
    static const uint8_t columns[5] = { 23,27,33,36,40 };                           // Name, value, name, value
    for (int i = first;i < 4;i++) {
        const char *tab = strchr(text,'\t');
        int length = (tab != NULL) ? (int)(tab - text) : (int)strlen(text),room = ((tab != NULL) ? columns[i + 1] : end) - columns[i];
        char part[20];
        if (tab != NULL && (i & 1)) room--;                                         // (A space before the next name)
        if (columns[i] + room > end) room = end - columns[i];
        if (length > room) length = room;
        if (length > 0) { memcpy(part,text,length);part[length] = '\0';_Text(columns[i],row,part,(i & 1) ? DBG_DATA : DBG_ADDRESS,DBG_BACKGROUND); }
        if (tab == NULL) return;
        text = tab + 1;
    }
}

static uint64_t frameStart = 0;                                                     // The cycle count when this frame began

/**
 * @brief      The machine calls this when each frame begins.
 */
void DBGNewFrame(void) { frameStart = ez80.totalCycles; }

static void _Cycles(int col,int row) {                                              // Since then (a reset can put the count back)
    char buffer[12];
    const uint64_t now = ez80.totalCycles;
    snprintf(buffer,sizeof(buffer),"%u",(unsigned)(now < frameStart ? now : now - frameStart));
    _Text(col,row,buffer,DBG_DATA,DBG_BACKGROUND);
}

/**
 * @brief      Fill the grid with the debugger screen.
 */
void DBGDrawScreen(void) {
    for (int row = 0;row < GRID_HEIGHT;row++) {
        workShift[row] = 0;
        for (int col = 0;col < GRID_WIDTH;col++) {
            work[row][col].character = ' ';
            work[row][col].colours = DBG_BACKGROUND;
        }
    }
    char buffer[48];
    uint32_t a = dbg.codeAddress;                                                   // Disassembly
    const uint32_t pc = ez80.pc;
    for (int row = 0;row < CODE_LINES;row++) {
        bool isPC = (a == pc);
        _Hex(0,row,a,6,isPC ? DBG_HIGHLIGHT : DBG_ADDRESS,((int)a == dbg.breakpoint) ? DBG_BREAKPOINT : DBG_BACKGROUND);
        int size = EZ80Disassemble(a,ez80.adl,dbgPeek,buffer);
        buffer[15] = '\0';
        _Text(7,row,buffer,isPC ? DBG_HIGHLIGHT : DBG_DATA,DBG_BACKGROUND);
        a = ez80.adl ? (a + size) & 0xFFFFFF : (a & 0xFF0000) | ((a + size) & 0xFFFF);
    }

    struct { const char *name;int value,digits; } regs[] = {                        // Registers
        { "BC",(int)ez80.r[EZ_BC].l,6 },{ "DE",(int)ez80.r[EZ_DE].l,6 },{ "HL",(int)ez80.r[EZ_HL].l,6 },{ "IX",(int)ez80.r[EZ_IX].l,6 },
        { "IY",(int)ez80.r[EZ_IY].l,6 },{ "SPL",(int)ez80.spl,6 },{ "SPS",(int)ez80.sps,4 },{ "A",ez80.a,2 }
    };
    for (int i = 0;i < 8;i++) {
        _Text(23,i,regs[i].name,DBG_ADDRESS,DBG_BACKGROUND);
        _Hex(27,i,regs[i].value,regs[i].digits,DBG_DATA,DBG_BACKGROUND);
    }

    _Text(30,7,"MB",DBG_ADDRESS,DBG_BACKGROUND);_Hex(32,7,ez80.mbase,2,DBG_DATA,DBG_BACKGROUND);

    static const char *flagNames[8] = { "S","Z","H","P","N","C","L","I" };          // Flags, 0 or 1. L is ADL
    const bool flags[8] = { ez80.f & EZ_FS,ez80.f & EZ_FZ,ez80.f & EZ_FH,ez80.f & EZ_FP,ez80.f & EZ_FN,ez80.f & EZ_FC,ez80.adl,ez80.iff1 };
    for (int i = 0;i < 8;i++) {
        _Text(35,i,flagNames[i],DBG_ADDRESS,DBG_BACKGROUND);
        _Text(37,i,flags[i] ? "1" : "0",DBG_DATA,DBG_BACKGROUND);
    }
    if (ez80.lines & EZ_LINE_IRQ) _Text(33,9,"IRQ",DBG_HIGHLIGHT,DBG_BACKGROUND);
    if (ez80.halted) _Text(37,9,"HLT",DBG_HIGHLIGHT,DBG_BACKGROUND);
    _Text(33,10,"BREAK",DBG_ADDRESS,DBG_BACKGROUND);
    if (dbg.breakpoint >= 0) _Hex(33,11,dbg.breakpoint,6,DBG_DATA,DBG_BACKGROUND);
    else _Text(33,11,"------",DBG_DATA,DBG_BACKGROUND);

    if (dbgInfo != NULL) {                                                          // The machine's own lines
        for (int i = 0;i < 7;i++) {
            buffer[0] = '\0';
            dbgInfo(i,buffer);
            _Fields(8 + i,0,(i >= 1 && i <= 3) ? 32 : 40,buffer);                   // (Not over the breakpoint)
        }
    }
    _Text(23,15,"CY",DBG_ADDRESS,DBG_BACKGROUND);
    _Cycles(27,15);

    a = dbg.dataAddress;                                                            // Memory, centred.
    for (int row = CODE_LINES+1;row < CODE_LINES+1+MEMORY_LINES;row++) {
        workShift[row] = (GRID_WIDTH - 2 * LEFT_MARGIN - MEMORY_WIDTH) * CELL_WIDTH / 2;
        _Hex(0,row,a,6,DBG_ADDRESS,DBG_BACKGROUND);
        for (int col = 0;col < 8;col++) {
            uint8_t c = dbgPeek(a);
            _Hex(7+col*3,row,c,2,DBG_DATA,DBG_BACKGROUND);
            char ch[2] = { (char)((c >= 0x20 && c < 0x7F) ? c : '.'),'\0' };
            _Text(31+col,row,ch,DBG_DATA,DBG_BACKGROUND);
            a = (a + 1) & 0xFFFFFF;
        }
    }

    for (int row = 0;row < GRID_HEIGHT;row++) {                                     // Copy the changes to the screen.
        dbgRowShift[row] = workShift[row];
        for (int col = 0;col < GRID_WIDTH;col++) {
            if (work[row][col].character != dbgGrid[row][col].character ||
                        work[row][col].colours != dbgGrid[row][col].colours) dbgGrid[row][col] = work[row][col];
        }
    }
}
