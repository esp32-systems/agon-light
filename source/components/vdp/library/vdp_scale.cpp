// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_scale.cpp
//      Purpose :   The picture, stretched to 960 x 720 on the display
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Pixels that a display's pixel is partly on are mixed, in quarters, so that lines are all as thick as each other. A row is
//      stretched across once, and kept for the display's lines that are partly the next row's.
//

#include "vdp_local.h"
extern "C" {
#include "common_module.h"
#include "display_module.h"
}
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define WIDTH       (960)
#define HEIGHT      (720)
#define LEFT        ((DSP_WIDTH - WIDTH) / 2)
#define ROW_BYTES   (WIDTH * DSP_BYTES_PER_PIXEL)
#define MOST_ROWS   (8)                                                             // That DSPRowOutput() does

static int width = 0,height = 0;
static uint8_t *seen = nullptr;                                                     // What the display has, in the 64 colours
static bool isWanted[VDP_MOST_HEIGHT + 1];                                          // These rows are different.
static struct { uint16_t from;uint8_t mix; } across[WIDTH],down[HEIGHT];            // Which pixel, and how many quarters of the next
static uint32_t colours[64];
static uint32_t *stretched[2] = { nullptr,nullptr };                                // The last two rows, across, and which they are
static int which[2] = { -1,-1 };
static bool all = true;

static void *_OnChip(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    #endif
}

template <typename T> static void _Plan(T *plan,int size,int from) {
    for (int i = 0;i < size;i++) {
        const int start = i * from,end = start + from;                              // In "size"ths of a pixel
        const int first = start / size,split = (first + 1) * size;
        int part = (end > split) ? ((end - split) * 4 + from / 2) / from : 0;
        plan[i].from = (part >= 4) ? first + 1 : first;
        plan[i].mix = (part >= 4 || first + 1 >= from) ? 0 : part;
        if (plan[i].from >= from) plan[i].from = from - 1;
    }
}

void VDPScaleStart(int w,int h) {
    if (seen == nullptr) {
        seen = (uint8_t *)VDPAllocate(VDP_MOST_WIDTH * VDP_MOST_HEIGHT);
        for (int i = 0;i < 2;i++) stretched[i] = (uint32_t *)_OnChip(ROW_BYTES + 8);
        for (int c = 0;c < 64;c++) colours[c] = ((c & 3) * 85 << 16) | (((c >> 2) & 3) * 85 << 8) | ((c >> 4) & 3) * 85;
    }
    if (w != width || h != height) {
        width = w;height = h;
        _Plan(across,WIDTH,w);_Plan(down,HEIGHT,h);
    }
    all = true;
}

#define EACH            (0xFEFEFEFEu)
static inline uint32_t _Half(uint32_t a,uint32_t b) { return (a & b) + (((a ^ b) & EACH) >> 1); }
static inline uint32_t _Mix(uint32_t a,uint32_t b,int quarters) {
    if (quarters == 0) return a;
    if (quarters == 2) return _Half(a,b);
    return (quarters == 1) ? _Half(a,_Half(a,b)) : _Half(b,_Half(a,b));
}

void KEEPINRAM(VDPScaleRow)(int y,const uint8_t *row) {
    uint8_t *was = seen + y * VDP_MOST_WIDTH;
    if (!all && memcmp(was,row,width) == 0) return;
    memcpy(was,row,width);
    isWanted[y] = true;
}

/**
 * @brief      A row, across. 4 pixels are 3 words.
 */
static const uint32_t *KEEPINRAM(_Across)(int y) {
    if (which[0] == y) return stretched[0];
    if (which[1] == y) return stretched[1];
    const int n = (which[0] < which[1]) ? 0 : 1;
    which[n] = y;
    const uint8_t *from = seen + y * VDP_MOST_WIDTH;
    uint32_t *to = stretched[n];
    uint32_t c[4];
    if (width * 3 == WIDTH) {                                                       // 320
        for (int x = 0;x < width;x += 4,to += 9) {
            const uint32_t a = colours[from[x]],b = colours[from[x + 1]],d = colours[from[x + 2]],e = colours[from[x + 3]];
            to[0] = a | (a << 24);to[1] = (a >> 8) | (a << 16);to[2] = (a >> 16) | (b << 8);to[3] = (b >> 24) | b | (b << 24);
            to[4] = (b >> 8) | (d << 16);to[5] = (d >> 16) | (d << 8);to[6] = d | (e << 24);to[7] = (e >> 8) | (e << 16);to[8] = (e >> 16) | (e << 8);
        }
        return stretched[n];
    }
    for (int x = 0;x < WIDTH;x += 4,to += 3) {
        for (int i = 0;i < 4;i++) {
            const int at = across[x + i].from,mix = across[x + i].mix;
            c[i] = colours[from[at]];
            if (mix != 0 && from[at] != from[at + 1]) c[i] = _Mix(c[i],colours[from[at + 1]],mix);
        }
        to[0] = c[0] | (c[1] << 24);to[1] = (c[1] >> 8) | (c[2] << 16);to[2] = (c[2] >> 16) | (c[3] << 8);
    }
    return stretched[n];
}

void KEEPINRAM(VDPScaleEnd)(void) {
    if (stretched[1] == nullptr) return;
    which[0] = which[1] = -1;
    for (int y = 0;y < HEIGHT;) {
        const int from = down[y].from,mix = down[y].mix;
        int count = 1;
        while (y + count < HEIGHT && count < MOST_ROWS && down[y + count].from == from && down[y + count].mix == mix) count++;
        if (isWanted[from] || (mix != 0 && isWanted[from + 1])) {
            const uint32_t *a = _Across(from),*b = (mix != 0) ? _Across(from + 1) : a;
            uint8_t *row = DSPRowBuffer();
            uint32_t *to = (uint32_t *)(row + LEFT * DSP_BYTES_PER_PIXEL);
            if (mix == 0) memcpy(to,a,ROW_BYTES);
            else if (mix == 2) for (int i = 0;i < ROW_BYTES / 4;i++) to[i] = _Half(a[i],b[i]);
            else for (int i = 0;i < ROW_BYTES / 4;i++) to[i] = _Mix(a[i],b[i],mix);
            DSPRowOutput(row,LEFT * DSP_BYTES_PER_PIXEL,ROW_BYTES,y,count);
        }
        y += count;
    }
    memset(isWanted,0,sizeof(isWanted));
    all = false;
}
