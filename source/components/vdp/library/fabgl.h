// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      fabgl.h
//      Purpose :   The graphics, keyboard, mouse and sound that the video processor's firmware uses
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

//
//      The firmware was written for a library called FabGL, which drives an ESP32's VGA pins. These are the parts of its interface
//      that the firmware uses, written anew for this : nothing here is from FabGL. A pixel is a byte : its place in the palette, or
//      its colour in a mode with 64 (2 bits each of red, green and blue, from the bottom).
//
//      Nothing waits to be drawn : it is, at once. Sprites and cursors are added to a line when it is shown (vdp_picture.cpp), so
//      what is under them is always there.
//

#include <functional>
#include <mutex>
#include "Stream.h"
#include "vdp_keys.h"
#include "types.h"
#include "esp32-hal-psram.h"

struct RGB888 {
    uint8_t R,G,B;
    RGB888() : R(0),G(0),B(0) { }
    RGB888(uint8_t r,uint8_t g,uint8_t b) : R(r),G(g),B(b) { }
    bool operator==(const RGB888 &c) const { return R == c.R && G == c.G && B == c.B; }
    bool operator!=(const RGB888 &c) const { return !(*this == c); }
    uint8_t to222() const { return (R >> 6) | ((G >> 6) << 2) | ((B >> 6) << 4); }
};
struct RGB222 {
    uint8_t R : 2,G : 2,B : 2;
    RGB222(const RGB888 &c) : R(c.R >> 6),G(c.G >> 6),B(c.B >> 6) { }
    uint8_t pack() const { return R | (G << 2) | (B << 4); }
};
struct RGBA8888 { uint8_t R,G,B,A; };
struct RGBA2222 {
    uint8_t R : 2,G : 2,B : 2,A : 2;
    RGBA2222(uint8_t r = 0,uint8_t g = 0,uint8_t b = 0,uint8_t a = 0) : R(r),G(g),B(b),A(a) { }
};

struct Point {
    int16_t X,Y;
    Point() : X(0),Y(0) { }
    Point(int x,int y) : X(x),Y(y) { }
    Point add(const Point &p) const { return Point(X + p.X,Y + p.Y); }
    Point sub(const Point &p) const { return Point(X - p.X,Y - p.Y); }
    bool operator==(const Point &p) const { return X == p.X && Y == p.Y; }
    bool operator!=(const Point &p) const { return !(*this == p); }
};

struct Rect {                                                                       // X2 and Y2 are in it.
    int16_t X1,Y1,X2,Y2;
    Rect() : X1(0),Y1(0),X2(0),Y2(0) { }
    Rect(int x1,int y1,int x2,int y2) : X1(x1),Y1(y1),X2(x2),Y2(y2) { }
    int width() const { return X2 - X1 + 1; }
    int height() const { return Y2 - Y1 + 1; }
    Point pos() const { return Point(X1,Y1); }
    Rect translate(int x,int y) const { return Rect(X1 + x,Y1 + y,X2 + x,Y2 + y); }
    Rect translate(const Point &p) const { return translate(p.X,p.Y); }
    Rect intersection(const Rect &r) const { return Rect(std::max(X1,r.X1),std::max(Y1,r.Y1),std::min(X2,r.X2),std::min(Y2,r.Y2)); }
    bool intersects(const Rect &r) const { return X1 <= r.X2 && X2 >= r.X1 && Y1 <= r.Y2 && Y2 >= r.Y1; }
    bool contains(int x,int y) const { return x >= X1 && x <= X2 && y >= Y1 && y <= Y2; }
};

enum class PixelFormat : uint8_t { Undefined,Native,Mask,RGBA2222,RGBA8888 };

struct Bitmap {                                                                     // The data is somebody else's.
    int16_t width,height;
    PixelFormat format;
    RGB888 foregroundColor;                                                         // Of a mask
    uint8_t *data;
    Bitmap() : width(0),height(0),format(PixelFormat::Undefined),data(nullptr) { }
    Bitmap(int w,int h,const void *d,PixelFormat f,bool = false) : width(w),height(h),format(f),foregroundColor(255,255,255),data((uint8_t *)d) { }
    Bitmap(int w,int h,const void *d,PixelFormat f,RGB888 colour,bool = false) : Bitmap(w,h,d,f) { foregroundColor = colour; }
    uint8_t get(int x,int y) const {                                                // 2 bits each, as RGBA2222. 0 in the top two is see through
        switch (format) {
            case PixelFormat::Mask: return (data[y * ((width + 7) >> 3) + (x >> 3)] & (0x80 >> (x & 7))) ? 0xC0 | foregroundColor.to222() : 0;
            case PixelFormat::RGBA8888: {
                const uint8_t *p = data + (y * width + x) * 4;
                return (p[0] >> 6) | ((p[1] >> 6) << 2) | ((p[2] >> 6) << 4) | (p[3] & 0xC0);
            }
            case PixelFormat::Undefined: return 0;
            default: return data[y * width + x];
        }
    }
    RGBA2222 getPixel2222(int x,int y) const { const uint8_t c = get(x,y);return RGBA2222(c & 3,(c >> 2) & 3,(c >> 4) & 3,c >> 6); }
};

typedef uint8_t CursorType_t;
enum CursorName : uint8_t {                                                         // The mouse's. (vdp_picture.cpp has them.)
    CursorArrow,CursorArrowSmall,CursorArrowPlain,CursorArrowShadow,CursorArrowBig,CursorPencil,CursorCross,CursorCrossOpen,CursorDot,
    CursorLeft,CursorRight,CursorDown,CursorUp,CursorFourWays,CursorSlope1,CursorSlope2,CursorUpDown,CursorLeftRight,CursorText,CursorCount
};

struct MouseButtons { uint8_t left : 1,middle : 1,right : 1; };
struct MouseDelta { int16_t deltaX,deltaY;int8_t deltaZ;MouseButtons buttons;bool overflowX,overflowY; };
struct MouseStatus { int16_t X,Y;int8_t wheelDelta;MouseButtons buttons; };

#define FONTINFOFLAGS_ITALIC    (1)
#define FONTINFOFLAGS_UNDERLINE (2)
#define FONTINFODLAGS_STRIKEOUT (4)
#define FONTINFOFLAGS_VARWIDTH  (8)

struct GlyphOptions {
    bool fillBackground = false;
    GlyphOptions &FillBackground(bool on) { fillBackground = on;return *this; }
};

namespace fabgl {

static inline int imin(int a,int b) { return a < b ? a : b; }
static inline int imax(int a,int b) { return a > b ? a : b; }
template <typename T> T tclamp(T v,T low,T high) { return v < low ? low : v > high ? high : v; }

using enum ::VirtualKey;
using ::RGB888;using ::Point;using ::Rect;using ::Bitmap;using ::MouseStatus;using ::MouseDelta;using ::VirtualKey;
using namespace ::std;

enum class PaintMode : uint8_t { Set,OR,AND,XOR,Invert,NoOp,ANDNOT,ORNOT };
struct PaintOptions { bool swapFGBG = false;PaintMode mode = PaintMode::Set; };
struct LineOptions { bool usePattern = false,omitFirst = false,omitLast = false; };
struct LinePattern {
    uint8_t pattern[8] = { 0xAA,0xAA,0xAA,0xAA,0xAA,0xAA,0xAA,0xAA };
    void setPattern(const uint8_t from[8]) { memcpy(pattern,from,8); }
};
struct FontInfo {
    uint8_t pointSize,width,height,ascent,inleading,exleading,flags;
    uint16_t weight,charset;
    const uint8_t *data;
    const uint32_t *chptr;
    uint16_t codepage;
};
struct Cursor { int16_t hotspotX,hotspotY;Bitmap bitmap; };

struct Sprite {
    int16_t x = 0,y = 0;
    const Bitmap **frames = nullptr;
    int16_t framesCount = 0,currentFrame = 0;
    PaintOptions paintOptions;
    uint8_t visible = 1,hardware = 0,allowDraw = 1;
    Sprite() { }
    Sprite(const Sprite &) = delete;
    ~Sprite() { free(frames); }
    const Bitmap *getFrame() const { return frames ? frames[currentFrame] : nullptr; }
    Sprite *setFrame(int n) { currentFrame = n;return this; }
    Sprite *nextFrame() { if (++currentFrame >= framesCount) currentFrame = 0;return this; }
    Sprite *addBitmap(const Bitmap *b) {
        const Bitmap **more = (const Bitmap **)realloc(frames,(framesCount + 1) * sizeof(Bitmap *));
        if (more != nullptr) { frames = more;frames[framesCount++] = b; }
        return this;
    }
    void clearBitmaps() { free(frames);frames = nullptr;framesCount = currentFrame = 0; }
    Sprite *moveTo(int px,int py) { x = px;y = py;return this; }
    Sprite *moveBy(int dx,int dy) { x += dx;y += dy;return this; }
};

// *******************************************************************************************
//
//                                         The display
//
// *******************************************************************************************

class VGABaseController {
    public:
        VGABaseController(int c) : colours(c) { }
        virtual ~VGABaseController();
        void begin() { }
        void end();
        void setResolution(const char *mode,int w = -1,int h = -1,bool isDouble = false);
        void enableBackgroundPrimitiveExecution(bool) { }
        void enableBackgroundPrimitiveTimeout(bool) { }
        int getScreenHeight() const { return height; }
        int getViewPortHeight() const { return pixels[0] ? height : 0; }            // Less than the screen's if there wasn't the memory
        bool isDoubleBuffered() const { return pixels[1] != nullptr; }
        void setSprites(Sprite *s,int count) { sprites = s;spriteCount = count;refreshSprites(); }
        void removeSprites() { spriteCount = shownCount = 0; }
        void refreshSprites();
        void setTextCursor(const Sprite *s) { textCursor = s; }
        void setMouseCursor(const Cursor *c) { hasMouse = c != nullptr;if (hasMouse) mouse = *c; }
        void setMouseCursor(CursorName n);
        void setMouseCursorPos(int x,int y) { mouseX = x;mouseY = y; }
        void swap();
        uint8_t toPixel(const RGB888 &c) const { return nearest[c.to222()]; }
        RGB888 fromPixel(uint8_t p) const;
        volatile uint32_t frameCounter = 0;

        //  For the canvas, and vdp_picture.cpp
        struct SHOWN { int16_t n,x,y,frame;PaintOptions options; };
        const int colours;
        int width = 0,height = 0,rate = 60;
        uint8_t *pixels[2] = { nullptr,nullptr };                                   // The second is shown, if there is one, and the first drawn on.
        uint8_t *changed = nullptr;                                                 // Each row, of what is shown
        uint8_t nearest[64];                                                        // What is drawn for each of the 64 colours
        uint8_t palette[64];                                                        // The colour of each
        struct EXTRA { uint16_t id;uint8_t palette[16];EXTRA *next; } *extras = nullptr; // The copper's
        uint16_t *signals = nullptr;                                                // Pairs : how many rows, and whose palette
        int signalCount = 0;
        bool isAllChanged = true;
        Sprite *sprites = nullptr;
        int spriteCount = 0,shownCount = 0;
        SHOWN *shown = nullptr;                                                     // The software ones, when they were last refreshed
        const Sprite *textCursor = nullptr;
        Cursor mouse;
        bool hasMouse = false;
        int mouseX = 0,mouseY = 0;
};

class VGAPalettedController : public VGABaseController {
    public:
        VGAPalettedController(int c) : VGABaseController(c) { }
        ~VGAPalettedController();
        void setPaletteItem(int n,const RGB888 &c);
        void updateRGB2PaletteLUT();
        void createPalette(uint16_t id);
        void deletePalette(uint16_t id);
        void setItemInPalette(uint16_t id,int n,const RGB888 &c);
        void updateSignalList(const uint16_t *list,int entries);
};
struct VGA2Controller : VGAPalettedController { VGA2Controller() : VGAPalettedController(2) { } };
struct VGA4Controller : VGAPalettedController { VGA4Controller() : VGAPalettedController(4) { } };
struct VGA8Controller : VGAPalettedController { VGA8Controller() : VGAPalettedController(8) { } };
struct VGA16Controller : VGAPalettedController { VGA16Controller() : VGAPalettedController(16) { } };
struct VGA64Controller : VGABaseController { VGA64Controller(); };

class Canvas {
    public:
        Canvas(VGABaseController *c);
        int getWidth() const { return width; }
        int getHeight() const { return height; }
        void waitCompletion(bool waitVSync = true);
        void noOp() { }
        void swapBuffers();
        void setPenColor(const RGB888 &c) { pen = c; }
        void setBrushColor(const RGB888 &c) { brush = c; }
        void setPaintOptions(const PaintOptions &p) { paint = p; }
        void setPenWidth(int w) { thickness = w; }
        void setLineOptions(const LineOptions &o) { line = o; }
        void setLinePattern(const LinePattern &p) { pattern = p; }
        void setLinePatternLength(int n) { patternLength = n < 1 ? 1 : n > 64 ? 64 : n; }
        void setLinePatternOffset(int n) { patternAt = n; }
        void setGlyphOptions(const GlyphOptions &o) { glyph = o; }
        void setClippingRect(const Rect &r) { clip = r.intersection(Rect(0,0,width - 1,height - 1)); }
        void setScrollingRegion(int x1,int y1,int x2,int y2) { region = Rect(x1,y1,x2,y2).intersection(Rect(0,0,width - 1,height - 1)); }
        void selectFont(const FontInfo *f) { font = f; }
        const FontInfo *getFontInfo() const { return font; }
        void moveTo(int x,int y) { at = Point(x,y); }
        Point getPosition() const { return at; }
        RGB888 getPixel(int x,int y);
        void setPixel(int x,int y);
        void lineTo(int x,int y);
        void fillRectangle(int x1,int y1,int x2,int y2);
        void fillRectangle(const Rect &r) { fillRectangle(r.X1,r.Y1,r.X2,r.Y2); }
        void drawPath(const Point *p,int count);
        void fillPath(const Point *p,int count);
        void drawEllipse(int x,int y,int w,int h) { drawEllipseSheared(x,y,w,h,0); }
        void fillEllipse(int x,int y,int w,int h) { fillEllipseSheared(x,y,w,h,0); }
        void drawEllipseSheared(int x,int y,int w,int h,int shear);
        void fillEllipseSheared(int x,int y,int w,int h,int shear);
        void drawArc(int x,int y,int x1,int y1,int x2,int y2) { _Round(0,x,y,x1,y1,x2,y2); }
        void fillSegment(int x,int y,int x1,int y1,int x2,int y2) { _Round(1,x,y,x1,y1,x2,y2); }
        void fillSector(int x,int y,int x1,int y1,int x2,int y2) { _Round(2,x,y,x1,y1,x2,y2); }
        void fillRow(const RGB888 &c,bool isLeft,bool isTo);                        // "isTo" : as far as that colour. Else while it is
        void floodFill(const RGB888 &c,bool isTo);
        void copyRect(int x,int y,int toX,int toY,int w,int h);
        void scroll(int dx,int dy);
        void drawChar(int x,int y,int c);
        void drawBitmap(int x,int y,const Bitmap *b);
        void drawTransformedBitmap(int x,int y,const Bitmap *b,const float *matrix,const float *inverse);
        void copyToBitmap(int x,int y,Bitmap *b);
        void clear();
    private:
        VGABaseController *to;
        int width,height;
        RGB888 pen { 255,255,255 },brush;
        PaintOptions paint;
        GlyphOptions glyph;
        LineOptions line;
        LinePattern pattern;
        int thickness = 1,patternLength = 8,patternAt = 0;
        Rect clip,region;
        const FontInfo *font = nullptr;
        Point at;
        uint8_t *_Row(int y) { return to->pixels[0] + y * width; }
        void _Changed(int y1,int y2);
        void _Dot(int x,int y,uint8_t colour);
        void _Span(int x1,int x2,int y,uint8_t colour);
        void _Line(int x1,int y1,int x2,int y2);
        void _Bitmap(int x,int y,const Bitmap *b);
        void _Round(int what,int x,int y,int x1,int y1,int x2,int y2);
};

// *******************************************************************************************
//
//                                    The keyboard and mouse
//
// *******************************************************************************************

struct KeyboardLayout { const char *name,*plain,*shifted,*alternate; };             // (vdp_keyboard.cpp)
extern const KeyboardLayout UKLayout,USLayout,GermanLayout,ItalianLayout,SpanishLayout,FrenchLayout,BelgianLayout,NorwegianLayout,JapaneseLayout,
                            USInternationalLayout,USInternationalAltLayout,SwissGLayout,SwissFLayout,DanishLayout,SwedishLayout,PortugueseLayout,
                            BrazilianPortugueseLayout,DvorakLayout;

struct CodePage { int number; };
struct CodePages { static const CodePage *get(int n) { static CodePage page;page.number = n;return &page; } };

struct VirtualKeyItem {
    VirtualKey vk;
    uint8_t down,scancode[8],ASCII;
    uint8_t CTRL : 1,LALT : 1,RALT : 1,SHIFT : 1,GUI : 1,CAPSLOCK : 1,NUMLOCK : 1,SCROLLLOCK : 1;
};
int virtualKeyToASCII(const VirtualKeyItem &item,const CodePage *page);             // -1 if it isn't one

class Keyboard {
    public:
        void setLayout(const KeyboardLayout *l) { layout = l; }
        const KeyboardLayout *getLayout() { return layout; }
        void setCodePage(const CodePage *) { }
        bool setTypematicRateAndDelay(int rate,int delay) { repeatRate = rate;repeatDelay = delay;return true; }
        bool getNextVirtualKey(VirtualKeyItem *item,int timeout = -1);
        bool isVKDown(VirtualKey vk) { return vk > VK_NONE && vk < VK_LAST && isDown[vk]; }
        void injectVirtualKey(VirtualKey vk,bool down,bool insert = false);
        void getLEDs(bool *num,bool *caps,bool *scroll) { *num = isNum;*caps = isCaps;*scroll = isScroll; }
        bool setLEDs(bool num,bool caps,bool scroll) { isNum = num;isCaps = caps;isScroll = scroll;return true; }
        void usbKey(uint8_t code,uint8_t modifiers,bool down);                      // From the computer
        void reset();
    private:
        static const int QUEUE = 64;
        const KeyboardLayout *layout = &UKLayout;
        int repeatRate = 100,repeatDelay = 500;
        bool isNum = true,isCaps = false,isScroll = false,isDown[VK_LAST] = { };
        uint16_t pressedAs[256] = { };
        VirtualKeyItem queue[QUEUE],repeating;
        volatile int in = 0,out = 0;
        int repeatCode = -1;
        uint32_t repeatAt = 0;
        void _Add(const VirtualKeyItem &item) { if (in - out < QUEUE) { queue[in % QUEUE] = item;in = in + 1; } }
};

class Mouse {
    public:
        bool isMouseAvailable() { return true; }
        void suspendPort() { }
        void resumePort() { }
        bool reset() { return true; }
        bool setSampleRate(int n) { return true; }
        bool setResolution(int n) { return true; }
        bool setScaling(int n) { return true; }
        int &movementAcceleration() { return acceleration; }
        int &wheelAcceleration() { return wheel; }
        void setupAbsolutePositioner(int w,int h,bool,VGABaseController *) { width = w;height = h;where.X = w / 2;where.Y = h / 2; }
        void terminateAbsolutePositioner() { }
        bool deltaAvailable() { return isMoved; }
        bool getNextDelta(MouseDelta *d,int timeout = -1);
        void updateAbsolutePosition(MouseDelta *d);
        MouseStatus &status() { return where; }
        void moved(int dx,int dy,int dz,int buttons);                               // From the computer
    private:
        int width = 640,height = 480,acceleration = 180,wheel = 60000;
        volatile bool isMoved = false;
        int x = 0,y = 0,z = 0,buttons = 0;
        MouseStatus where = { };
};

struct PS2Controller {
    static void begin() { }
    static Keyboard *keyboard();
    static Mouse *mouse();
};

// *******************************************************************************************
//
//                                            Sound
//
// *******************************************************************************************

class WaveformGenerator {                                                           // Each sample is -128 to 127, with its volume.
    public:
        virtual ~WaveformGenerator() { }
        virtual void setFrequency(int hertz) = 0;
        virtual int getSample() = 0;
        virtual void setSampleRate(int hertz) { rate = hertz; }
        int sampleRate() const { return rate; }
        void setVolume(int v) { loud = v; }
        int volume() const { return loud; }
        bool enabled() const { return isOn; }
        void enable(bool on) { isOn = on; }
        void setDuration(uint32_t samples) { left = samples; }                      // It isn't used by the firmware.
        uint32_t duration() const { return left; }
        void decDuration() { }
    private:
        volatile int loud = 100;
        volatile bool isOn = false;
        int rate = 16384;
        uint32_t left = 0xFFFFFFFF;
};

class PhaseWaveform : public WaveformGenerator {                                    // Those that go round
    public:
        void setFrequency(int hertz) { frequency = hertz;_Step(); }
        void setSampleRate(int hertz) { WaveformGenerator::setSampleRate(hertz);_Step(); }
        int getSample() { const int s = _At(phase);phase += step;return s * volume() / 127; }
    protected:
        virtual int _At(uint32_t phase) = 0;
    private:
        int frequency = 0;
        uint32_t phase = 0,step = 0;
        void _Step() { step = (uint32_t)(((uint64_t)frequency << 32) / sampleRate()); }
};
class SineWaveformGenerator : public PhaseWaveform { int _At(uint32_t p); };
class SquareWaveformGenerator : public PhaseWaveform {
        int duty = 127;
        int _At(uint32_t p) { return (int)(p >> 24) <= duty ? 127 : -127; }
    public:
        void setDutyCycle(int d) { duty = d; }
};
class TriangleWaveformGenerator : public PhaseWaveform { int _At(uint32_t p) { const int v = p >> 23;return (v < 256 ? v : 511 - v) - 128; } };
class SawtoothWaveformGenerator : public PhaseWaveform { int _At(uint32_t p) { return (int)(p >> 24) - 128; } };
class NoiseWaveformGenerator : public WaveformGenerator {
        uint32_t noise = 0xFAB7;
    public:
        void setFrequency(int hertz) { }
        int getSample();
};
class VICNoiseGenerator : public WaveformGenerator {                                // As a VIC-20's
        int frequency = 0,clock = 0x3F,bits = 0,out = 0,step = 0;
        uint32_t part = 0;
        uint16_t shift = 0xFFFF;
    public:
        void setFrequency(int hertz);
        int getSample();
};

class SoundGenerator {
    public:
        SoundGenerator(int sampleRate = 16384);
        ~SoundGenerator();
        void attach(WaveformGenerator *w);
        void detach(WaveformGenerator *w);
        void clear();
        bool play(bool on) { const bool was = isPlaying;isPlaying = on;return was; }
        void setVolume(int v) { loud = v; }
        int volume() { return loud; }
        int sampleRate() const { return rate; }
        void make(int16_t *to,int count);                                           // For the computer
    private:
        static const int MOST = 32;
        WaveformGenerator *waves[MOST];
        int count = 0,loud = 127;
        const int rate;
        volatile bool isPlaying = false;
        std::mutex lock;
};

// *******************************************************************************************
//
//                                        The terminal
//
// *******************************************************************************************

class Terminal {                                                                    // vdp_terminal.cpp
    public:
        ~Terminal() { deactivate(); }
        void begin(VGABaseController *c);
        void connectSerialPort(Stream &s) { port = &s;port->write((uint8_t)0x11); }     // It says that it is ready (XON)
        void enableCursor(bool on) { hasCursor = on; }
        void loadFont(const FontInfo *f);
        void write(uint8_t c);
        void deactivate();
        void update();                                                              // Its keys, and its cursor
        std::function<void(VirtualKeyItem *)> onVirtualKeyItem;
        std::function<void(const char *)> onUserSequence;
    private:
        struct CELL { uint8_t c,colours,style; };                                   // Foreground in the low 4 bits of "colours"
        VGABaseController *controller = nullptr;
        Canvas *canvas = nullptr;
        Stream *port = nullptr;
        const FontInfo *font = nullptr;
        CELL *cells = nullptr;
        bool hasCursor = false,isCursorDrawn = false,isWrapping = true,isWrapDue = false,isInsert = false,isKeypad = false,isCursorKeys = false,
             isOrigin = false,isGraphics[2] = { false,false },isNewLine = false;
        int columns = 0,rows = 0,x = 0,y = 0,top = 0,bottom = 0,savedX = 0,savedY = 0,set = 0,state = 0;
        CELL now = { ' ',7,0 },saved = { ' ',7,0 };
        int numbers[16],count = 0,userLength = 0;
        char mark = 0,user[64];
        uint32_t flashAt = 0;
        void _Draw(int column,int row,bool isCursor);
        void _HideCursor() { if (isCursorDrawn) { isCursorDrawn = false;_Draw(x,y,false); } }
        void _Clear(int from,int to);                                               // Cells
        void _Scroll(int first,int last,int by);                                    // Up, if it is more than 0
        void _NewLine();
        void _Character(uint8_t c);
        void _Sequence(char c);
        void _Colours();
        void _Say(const char *text) { if (port) port->print(text); }
        void _Key(VirtualKeyItem *item);
};

}

using fabgl::Sprite;using fabgl::Canvas;using fabgl::WaveformGenerator;using fabgl::SineWaveformGenerator;using fabgl::SquareWaveformGenerator;
using fabgl::TriangleWaveformGenerator;using fabgl::SawtoothWaveformGenerator;using fabgl::NoiseWaveformGenerator;using fabgl::VICNoiseGenerator;
using fabgl::VirtualKeyItem;

//      Each is its size and its frames a second.
#define VGA_640x480_60Hz        "640x480@60"
#define VGA_512x384_60Hz        "512x384@60"
#define VGA_320x200_75Hz        "320x200@75"
#define VGA_320x200_70Hz        "320x200@70"
#define QVGA_320x240_60Hz       "320x240@60"
#define SVGA_800x600_60Hz       "800x600@60"
#define SVGA_1024x768_60Hz      "1024x768@60"
#define QSVGA_640x512_60Hz      "640x512@60"
#define QSVGA_640x256_60Hz      "640x256@60"
