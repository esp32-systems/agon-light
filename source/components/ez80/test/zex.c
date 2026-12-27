// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zex.c
//      Purpose :   Run Frank Cringle's ZEXDOC, a CP/M program, in Z80 mode
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      zex <zexdoc.com> [first test] [how many]      MBASE is 04, so it checks that too.
//
//      Three of its 67 can't be done : 50 has LD B,B and so on, which are suffixes here, and 59 and 60 have SLL. The eZ80 hasn't got
//      either. So do 0 to 49, 51 to 58, and 61 on.
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static uint8_t memory[1 << 24];
#define EZ80_READ(a)        memory[(a) & 0xFFFFFF]
#define EZ80_WRITE(a,d)     memory[(a) & 0xFFFFFF] = (d)
#define EZ80_IN(p)          (0xFF + (p) * 0)
#define EZ80_OUT(p,d)       { (void)(p);(void)(d); }
#define EZ80_CODE_AT(a)     memory
#include "ez80_execute.h"

#define BASE 0x040000

int main(int argc,char **argv) {
    FILE *f = (argc > 1) ? fopen(argv[1],"rb") : NULL;
    if (f == NULL) return 2;
    if (fread(memory + BASE + 0x100,1,0xF000,f) == 0) return 2;
    fclose(f);
    uint8_t *m = memory + BASE;
    if (argc > 3) {                                                                 // Only some : its table is at the word at 0113.
        const int table = 0x13A,first = atoi(argv[2]),many = atoi(argv[3]);
        int all = 0;
        while (m[table + all * 2] | m[table + all * 2 + 1]) all++;
        if (first >= all) return 0;
        memmove(m + table,m + table + first * 2,(all - first + 1) * 2);
        if (many < all - first) m[table + many * 2] = m[table + many * 2 + 1] = 0;
    }
    EZ80Reset();
    m[5] = 0x76;m[6] = 0;m[7] = 0xF0;m[0] = 0x76;                                   // HALT at both. Its stack is at F000.
    ez80.mbase = BASE >> 16;ez80.pc = BASE + 0x100;ez80.sps = 0xF000;
    int wrong = 0,at = 0;
    char line[256];
    while (1) {
        while (!ez80.halted) EZ80Execute(1000000);
        if ((ez80.pc & 0xFFFF) != 6) break;
        const int c = ez80.r[EZ_BC].l & 0xFF;
        char one[2] = { ez80.r[EZ_DE].l & 0xFF,0 };
        const char *text = one;
        int length = 1;
        if (c == 9) { text = (char *)m + (ez80.r[EZ_DE].l & 0xFFFF);length = strchr(text,'$') - text; }
        for (int i = 0;i < length;i++) {
            if (at < 255) line[at++] = text[i];
            if (text[i] == '\n') { line[at] = 0;if (strstr(line,"ERROR")) wrong++;at = 0; }
        }
        printf("%.*s",length,text);
        ez80.pc = BASE | m[ez80.sps] | (m[ez80.sps + 1] << 8);ez80.sps += 2;ez80.halted = false;
    }
    line[at] = 0;                                                                  // It says this without a new line
    const bool finished = strstr(line,"Tests complete") != NULL;
    printf("\n%d wrong%s\n",wrong,finished ? "" : ", but it STOPPED at an instruction that the eZ80 hasn't got : the parts after it weren't done");
    return wrong != 0 || !finished;
}
