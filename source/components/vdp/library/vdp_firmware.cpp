// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_firmware.cpp
//      Purpose :   The Agon's own firmware, compiled over the library
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The files in ../firmware are agon-vdp's, by Dean Belfield, Steve Sims and others (MIT licence). See the README there for what
//      isn't as they made it. All of it is one file to the compiler, as it was to theirs.
//

#include <memory>
#include <functional>
#include <vector>
#include <list>
#include <deque>
#include <array>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <variant>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <limits>
#include <type_traits>
#include <numeric>
#include "vdp_local.h"

uint32_t startup_screen_mode = 0;
#define USERSPACE
static inline void disableCore0WDT() { }
static inline void disableCore1WDT() { }
#include "HardwareSerial.h"
HardwareSerial Serial2(2);

void print(char const *text);
void printFmt(const char *format,...);
void processLoop(void *parameter);
void boot_screen();
bool processTerminal();
#include "video.ino"

const fabgl::FontInfo *VDPDefaultFont(void) { return &FONT_AGON; }
void VDPSoundTick(void) {
    for (int i = 0;i < MAX_AUDIO_CHANNELS;i++) if (audioChannels[i]) audioChannels[i]->loop(VDPMilliseconds());
}

/**
 * @brief      Everything it keeps, as it was when it was turned on. (There, the memory is cleared.)
 */
void VDPForget(void) {
    vdpNow = nullptr;
    Terminal = nullptr;terminalState = TerminalState::Disabled;
    delete processor;processor = nullptr;
    ::new (&Serial2) HardwareSerial(2);                                             // (That destroyed it.)
    for (int i = 0;i < MAX_AUDIO_CHANNELS;i++) { delete audioChannels[i];audioChannels[i] = nullptr; }
    delete soundGenerator;soundGenerator = nullptr;
    canvas = nullptr;_VGAController = nullptr;
    for (int i = 0;i < MAX_SPRITES;i++) { sprites[i].clearBitmaps();sprites[i].visible = 0;sprites[i].hardware = 0;sprites[i].x = sprites[i].y = 0;sprites[i].paintOptions = fabgl::PaintOptions(); }
    numsprites = current_sprite = 0;
    contextStacks.clear();samples.clear();fonts.clear();mouseCursors.clear();
    buffers.clear();callbackBuffers.clear();matrixMetadata.clear();
    bitmaps.clear();bitmapUsers.clear();featureFlags.clear();{ EventQueue::value_type gone;while (eventQueue.pop(gone)) { } }
    ttxtMode = legacyModes = rectangularPixels = consoleMode = printerOn = initialised = false;
    controlKeys = true;_VGAColourDepth = -1;lastFrameCounter = 0;videoMode = 0;
    _keycode = kbRegion = 0;kbEnabled = mouseEnabled = mouseVisible = false;
    kbRepeatDelay = 500;kbRepeatRate = 100;mCursor = MOUSE_DEFAULT_CURSOR;
    mSampleRate = MOUSE_DEFAULT_SAMPLERATE;mResolution = MOUSE_DEFAULT_RESOLUTION;mScaling = MOUSE_DEFAULT_SCALING;
    mAcceleration = MOUSE_DEFAULT_ACCELERATION;mWheelAcc = MOUSE_DEFAULT_WHEELACC;
    getKeyboard()->reset();
}

void VDPProgram(void) {
    setup();
    setupKeyboardAndMouse();
    processor->wait_eZ80();
    for (;;) {
        VDPService();
        if (processTerminal()) { if (Terminal) Terminal->update();if (VDPBytesWaiting() == 0) VDPWait();continue; }
        processor->processNext();
    }
}

int VDPSoundRate(void) { return vdpSound ? vdpSound->sampleRate() : 16384; }
void VDPGetSize(int *width,int *height,int *colours) {
    const fabgl::VGABaseController *c = vdpNow;
    *width = c ? c->width : 640;*height = c ? c->height : 480;*colours = c ? c->colours : 16;
}
