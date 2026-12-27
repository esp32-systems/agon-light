// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp.cpp
//      Purpose :   Send the video processor a file of VDU codes, and save its picture
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      vdp <codes> <picture.ppm> [<resets>]

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vdp_module.h"
extern "C" {
#include "display_module.h"
}

static uint8_t picture[DSP_WIDTH * DSP_HEIGHT * 3],row[DSP_WIDTH * 3];
extern "C" uint8_t *DSPRowBuffer(void) { return row; }
extern "C" void DSPRowOutput(uint8_t *data,int first,int size,int y,int count) {
    for (int i = 0;i < count;i++) memcpy(picture + (y + i) * DSP_WIDTH * 3 + first,data + first,size);
}
extern "C" void *VDPAllocate(size_t size) { return malloc(size); }

int main(int argc,char *argv[]) {
    uint64_t now = 0;
    int c;
    if (argc < 3 || !VDPInitialise()) return 1;
    for (int n = (argc > 3) ? atoi(argv[3]) : 0;n >= 0;n--) {
        FILE *f = fopen(argv[1],"rb");
        if (f == NULL) return 1;
        static const uint8_t hello[] = { 23,0,0x80,1 };
        for (unsigned i = 0;i < sizeof(hello);i++) VDPSend(hello[i]);
        for (bool isMore = true;isMore || (now % 1000000) != 0;now += 1000) {
            while (isMore && VDPIsReady()) { if ((c = fgetc(f)) == EOF) isMore = false; else VDPSend(c); }
            VDPRunTo(now);
            while ((c = VDPReceive()) >= 0) printf("%02X ",c);
            if (now % 17000 == 0) { VDPVerticalSync();VDPDraw(false); }
        }
        fclose(f);
        printf("\n");
        if (n > 0) { VDPReset();VDPRunTo(now); }
    }
    VDPDraw(false);
    FILE *p = fopen(argv[2],"wb");
    fprintf(p,"P6\n%d %d\n255\n",DSP_WIDTH,DSP_HEIGHT);
    for (int i = 0;i < DSP_WIDTH * DSP_HEIGHT;i++) { fputc(picture[i * 3 + 2],p);fputc(picture[i * 3 + 1],p);fputc(picture[i * 3],p); }
    fclose(p);
    return 0;
}
