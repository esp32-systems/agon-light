// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_picture.cpp
//      Purpose :   The display : what is drawn on, its palettes, sprites and cursors
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A row is made in the 64 colours that the VGA had, with the sprites and cursors on it. If it is the same as the last time,
//      nothing else is done. Else it is stretched to the display (vdp_scale.cpp).
//

#include "fabgl.h"
#include "vdp_local.h"

namespace fabgl {

// *******************************************************************************************
//
//                                         What is drawn on
//
// *******************************************************************************************

VGABaseController::~VGABaseController() {
    end();
    while (extras != nullptr) { EXTRA *next = extras->next;free(extras);extras = next; }
    free(signals);free(shown);
}

void VGABaseController::end() {
    free(pixels[0]);free(pixels[1]);free(changed);
    pixels[0] = pixels[1] = changed = nullptr;
}

/**
 * @param[in]  mode      Its width, height and rate : "640x480@60" is somewhere in it, perhaps with Hz after it, and other numbers
 */
void VGABaseController::setResolution(const char *mode,int w,int h,bool isDouble) {
    while (*mode != '\0' && !isdigit((uint8_t)*mode)) mode++;
    if (sscanf(mode,"%dx%d@%d",&width,&height,&rate) != 3) return;
    end();
    pixels[0] = (uint8_t *)VDPAllocate(width * height);
    changed = (uint8_t *)VDPAllocate(height);
    if (isDouble) pixels[1] = (uint8_t *)VDPAllocate(width * height);
    if (pixels[0] == nullptr || changed == nullptr || (isDouble && pixels[1] == nullptr)) { end();return; }
    memset(pixels[0],0,width * height);memset(changed,1,height);
    if (isDouble) memset(pixels[1],0,width * height);
    isAllChanged = true;
    vdpNow = this;
}

void VGABaseController::swap() { if (pixels[1] != nullptr) { std::swap(pixels[0],pixels[1]);memset(changed,1,height); } }

VGA64Controller::VGA64Controller() : VGABaseController(64) { for (int i = 0;i < 64;i++) palette[i] = nearest[i] = i; }

RGB888 VGABaseController::fromPixel(uint8_t p) const {
    const uint8_t c = palette[p & (colours - 1)];
    return RGB888((c & 3) * 85,((c >> 2) & 3) * 85,((c >> 4) & 3) * 85);
}

VGAPalettedController::~VGAPalettedController() { }

void VGAPalettedController::setPaletteItem(int n,const RGB888 &c) { palette[n & (colours - 1)] = c.to222();isAllChanged = true; }

void VGAPalettedController::updateRGB2PaletteLUT() {
    for (int c = 0;c < 64;c++) {
        int best = INT_MAX;
        for (int i = 0;i < colours;i++) {
            int far = 0;
            for (int s = 0;s < 6;s += 2) { const int d = ((c >> s) & 3) - ((palette[i] >> s) & 3);far += d * d; }
            if (far < best) { best = far;nearest[c] = i; }
        }
    }
}

static VGABaseController::EXTRA *_Find(VGABaseController::EXTRA *e,uint16_t id) { while (e != nullptr && e->id != id) e = e->next;return e; }

void VGAPalettedController::createPalette(uint16_t id) {
    if (id == 0) return;                                                            // That is the usual one.
    EXTRA *e = _Find(extras,id);
    if (e == nullptr) {
        e = (EXTRA *)malloc(sizeof(EXTRA));
        if (e == nullptr) return;
        e->id = id;e->next = extras;extras = e;
    }
    memcpy(e->palette,palette,16);
    isAllChanged = true;
}

void VGAPalettedController::deletePalette(uint16_t id) {
    for (EXTRA **e = &extras;*e != nullptr;) {
        if ((*e)->id != id && id != 65535) { e = &(*e)->next;continue; }
        EXTRA *gone = *e;*e = gone->next;free(gone);
    }
    isAllChanged = true;
}

void VGAPalettedController::setItemInPalette(uint16_t id,int n,const RGB888 &c) {
    if (id == 0) { setPaletteItem(n,c);return; }
    if (_Find(extras,id) == nullptr) createPalette(id);
    EXTRA *e = _Find(extras,id);
    if (e != nullptr) e->palette[n & (colours - 1)] = c.to222();
    isAllChanged = true;
}

void VGAPalettedController::updateSignalList(const uint16_t *list,int entries) {
    uint16_t *copy = (uint16_t *)malloc(entries * 4 + 4);
    if (copy == nullptr) return;
    memcpy(copy,list,entries * 4);
    free(signals);
    signals = copy;signalCount = entries;isAllChanged = true;
}

// *******************************************************************************************
//
//                                      Sprites and cursors
//
// *******************************************************************************************

/**
 * @brief      Those that the VDP draws on the picture move only now. The "hardware" ones move when they do.
 */
void VGABaseController::refreshSprites() {
    SHOWN *more = (SHOWN *)realloc(shown,(spriteCount + 1) * sizeof(SHOWN));
    if (more == nullptr) return;
    shown = more;shownCount = 0;
    for (int i = 0;i < spriteCount;i++) {
        const Sprite &s = sprites[i];
        if (s.visible && s.allowDraw && !s.hardware && s.framesCount != 0) shown[shownCount++] = { (int16_t)i,s.x,s.y,s.currentFrame,s.paintOptions };
    }
}

static const char *const cursorShapes[CursorCount] = {                              // Hot spot, then rows. # white, . black
    "00#./#.#./#..#./#...#./#....#./#.....#./#......#/#..####/#.##/##",
    "00##/#.#/#..#/#...#/#..##/###",
    "00#/##/###/####/#####/######/###/# #",
    "00##/#.#/#..#/#...#/#....#/#.....#/#......#/#...###/#.##../##../#..",
    "00##/#.#/#..#/#...#/#....#/#.....#/#......#/#.......#/#........#/#.....###/#..#..#/#.# #..#/##  #..#/     ##",
    "0b         ##/        #..#/       #.#..#/      #...#.#/     #.....#/    #.....#/   #.....#/  #.....#/ ##....#/ #.#..#/#...##/####",
    "55     #/     #/     #/     #/     #/###########/     #/     #/     #/     #/     #",
    "55    ###/    #.#/    #.#/    #.#/#####.#####/#.........#/#####.#####/    #.#/    #.#/    #.#/    ###",
    "11 #/###/ #",
    "04    ##/   #.#/  #..#/ #...######/#.........#/ #...######/  #..#/   #.#/    ##",
    "a4     ##/     #.#/     #..#/######...#/#.........#/######...#/     #..#/     #.#/     ##",
    "4a   ###/   #.#/   #.#/   #.#/   #.#/####.####/#.......#/ #.....#/  #...#/   #.#/    #",
    "40    #/   #.#/  #...#/ #.....#/#.......#/####.####/   #.#/   #.#/   #.#/   #.#/   ###",
    "55     #/    ###/   # # #/  #  #  #/ #   #   #/###########/ #   #   #/  #  #  #/   # # #/    ###/     #",
    "44#####/#...#/#..#/#.#.#/##  #.#/    #.#.#/     #..#/    #...#/    #####",
    "44    #####/    #...#/     #..#/    #.#.#/##  #.#/#.#.#/#..#/#...#/#####",
    "36   #/  #.#/ #...#/#.....#/###.###/  #.#/  #.#/  #.#/###.###/#.....#/ #...#/  #.#/   #",
    "63   ##   ##/  #.#   #.#/ #..#####..#/#...........#/ #..#####..#/  #.#   #.#/   ##   ##",
    "35### ###/   #/   #/   #/   #/   #/   #/   #/   #/   #/### ###"
};
static uint8_t cursorPixels[16 * 16];

void VGABaseController::setMouseCursor(CursorName n) {
    if (n >= CursorCount) n = CursorArrow;
    const char *p = cursorShapes[n];
    #define HEX(c) (((c) >= 'a') ? (c) - 'a' + 10 : (c) - '0')
    mouse.hotspotX = HEX(p[0]);mouse.hotspotY = HEX(p[1]);
    memset(cursorPixels,0,sizeof(cursorPixels));
    int x = 0,y = 0;
    for (p += 2;*p != '\0';p++) {
        if (*p == '/') { x = 0;y++;continue; }
        if (x < 16 && y < 16 && *p != ' ') cursorPixels[y * 16 + x] = (*p == '#') ? 0xFF : 0xC0;
        x++;
    }
    mouse.bitmap = Bitmap(16,16,cursorPixels,PixelFormat::RGBA2222);
    hasMouse = true;
}

static inline uint8_t _Mixed(uint8_t was,uint8_t c,PaintMode mode,uint8_t all) {
    switch (mode) {
        case PaintMode::OR: return was | c;
        case PaintMode::AND: return was & c;
        case PaintMode::XOR: return was ^ c;
        case PaintMode::Invert: return was ^ all;
        case PaintMode::NoOp: return was;
        case PaintMode::ANDNOT: return was & (c ^ all);
        case PaintMode::ORNOT: return was | (c ^ all);
        default: return c;
    }
}

static void _AddBitmap(uint8_t *row,int width,int y,const Bitmap *b,int atX,int atY,PaintMode mode,const uint8_t *nearest,uint8_t all) {
    y -= atY;
    if (b == nullptr || b->data == nullptr || y < 0 || y >= b->height) return;
    for (int x = std::max(0,-atX);x < b->width && atX + x < width;x++) {
        const uint8_t c = b->get(x,y);
        if (c & 0xC0) row[atX + x] = _Mixed(row[atX + x],nearest ? nearest[c & 63] : c & 63,mode,all);
    }
}

}

// *******************************************************************************************
//
//                                         A picture
//
// *******************************************************************************************

using namespace fabgl;

VGABaseController *vdpNow = nullptr;

struct SPAN { int16_t top,bottom; };                                                // Rows that sprites were on the last time

static bool _Overlaps(const SPAN &s,int y) { return y >= s.top && y <= s.bottom; }

/**
 * @brief      Show what has changed. Rows with nothing moving on them, and that nothing was drawn on, aren't even looked at.
 */
void VDPMakePicture(bool all) {
    static uint8_t marks[VDP_MOST_HEIGHT],row[VDP_MOST_WIDTH],was[VDP_MOST_HEIGHT];
    VGABaseController *c = vdpNow;
    if (c == nullptr || c->pixels[0] == nullptr || c->width > VDP_MOST_WIDTH || c->height > VDP_MOST_HEIGHT) return;
    static int lastWidth = 0,lastHeight = 0;
    if (c->width != lastWidth || c->height != lastHeight) { lastWidth = c->width;lastHeight = c->height;all = true; }
    if (all) VDPScaleStart(c->width,c->height);
    if (c->isAllChanged) { c->isAllChanged = false;all = true; }

    const uint8_t *screen = c->pixels[1] ? c->pixels[1] : c->pixels[0];
    memset(marks,0,c->height);                                                      // 1 : something is on this row
    #define MARK(b,y) if ((b) != nullptr) for (int _y = std::max(0,(int)(y));_y < std::min(c->height,(y) + (b)->height);_y++) marks[_y] = 1;
    struct { const Bitmap *b;int x,y;PaintMode mode;bool isSoftware; } on[MAX_ON_PICTURE];
    int count = 0;
    #define ADD(...) if (count < MAX_ON_PICTURE) { on[count] = { __VA_ARGS__ };MARK(on[count].b,on[count].y);count++; }
    for (int i = 0;i < c->shownCount;i++) {
        const VGABaseController::SHOWN &s = c->shown[i];
        const Sprite &from = c->sprites[s.n];
        if (from.visible && s.frame < from.framesCount) ADD(from.frames[s.frame],s.x,s.y,s.options.mode,true);
    }
    for (int i = 0;i < c->spriteCount;i++) {
        const Sprite &s = c->sprites[i];
        if (s.hardware && s.visible && s.framesCount != 0) ADD(s.getFrame(),s.x,s.y,s.paintOptions.mode,false);
    }
    if (c->textCursor != nullptr && c->textCursor->visible && c->textCursor->framesCount != 0)
        ADD(c->textCursor->getFrame(),c->textCursor->x,c->textCursor->y,c->textCursor->paintOptions.mode,false);
    if (c->hasMouse) ADD(&c->mouse.bitmap,c->mouseX - c->mouse.hotspotX,c->mouseY - c->mouse.hotspotY,PaintMode::Set,false);

    const uint8_t *palette = c->palette;
    int signal = 0,left = (c->signalCount != 0) ? c->signals[0] : 0;
    auto choose = [&]() {
        if (signal >= c->signalCount) return;
        const uint16_t id = c->signals[signal * 2 + 1];
        const VGABaseController::EXTRA *e = c->extras;
        while (e != nullptr && e->id != id) e = e->next;
        palette = (e != nullptr) ? e->palette : c->palette;
    };
    choose();
    for (int y = 0;y < c->height;y++) {
        while (signal < c->signalCount && left <= 0 && c->signals[signal * 2] != 0) {
            if (++signal >= c->signalCount) break;                                  // The last one stays to the bottom.
            left = c->signals[signal * 2];
            choose();
        }
        left--;
        const bool isBusy = marks[y] != 0;
        if (all || c->changed[y] || isBusy || was[y]) {
            c->changed[y] = 0;
            const uint8_t *from = screen + y * c->width;
            if (isBusy) {
                memcpy(row,from,c->width);
                for (int i = 0;i < count;i++) if (on[i].isSoftware) _AddBitmap(row,c->width,y,on[i].b,on[i].x,on[i].y,on[i].mode,c->nearest,c->colours - 1);
                from = row;
            }
            if (c->colours == 64) { if (from != row) memcpy(row,from,c->width); }
            else for (int x = 0;x < c->width;x++) row[x] = palette[from[x] & 15];
            if (isBusy) for (int i = 0;i < count;i++) if (!on[i].isSoftware) _AddBitmap(row,c->width,y,on[i].b,on[i].x,on[i].y,on[i].mode,nullptr,63);
            VDPScaleRow(y,row);
        }
        was[y] = isBusy;
    }
    VDPScaleEnd();
}
