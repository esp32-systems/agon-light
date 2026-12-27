// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_task.cpp
//      Purpose :   Running the firmware beside the rest, and its serial link
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      On the PC it is a coroutine : VDPRunTo() goes to it, and it comes back when it has nothing to do. On the board it is a task
//      on the other core. A reset is thrown from wherever it waits, so that everything it has is given back on the way out.
//

#include "vdp_local.h"
#include <atomic>
#include <exception>
extern "C" {
#include "common_module.h"
}

#define TO_VDP      (4096)                                                          // Powers of 2
#define FROM_VDP    (4096)
#define MOST_TO     (256 + 128)                                                     // But it asks for no more when it has this many : its buffer, and the
#define MOST_FROM   (128)                                                           // ESP32's own. It waits if there are this many that weren't taken
#define STACK_SIZE  (256 * 1024)

struct RESETTING { };

static uint8_t toVDP[TO_VDP],fromVDP[FROM_VDP];
static std::atomic<uint32_t> toIn,toOut,fromIn,fromOut;
static std::atomic<uint32_t> milliseconds,resetsAsked,resetsDone;
static std::atomic<bool> isDrawWanted,isDrawAll;
static bool isRunning = false;                                                      // In the firmware, so that a reset can be thrown
static uint32_t ticked = 0;

static void _CheckReset(void) {
    if (isRunning && resetsAsked != resetsDone && std::uncaught_exceptions() == 0) { isRunning = false;throw RESETTING(); }
}

static void _Forever(void) {
    for (;;) {
        resetsDone = resetsAsked.load();
        toOut = toIn.load();fromIn = fromOut.load();
        try { isRunning = true;VDPProgram(); }
        catch (const RESETTING &) { }
        catch (const std::exception &) { resetsAsked++; }                           // Out of memory. The real one restarts too.
        isRunning = false;
        VDPForget();
    }
}

int VDPBytesWaiting(void) { return toIn - toOut; }
int VDPPeekByte(void) { return (toIn == toOut) ? -1 : toVDP[toOut % TO_VDP]; }
int VDPTakeByte(void) {
    if (toIn == toOut) return -1;
    const uint8_t b = toVDP[toOut % TO_VDP];
    toOut++;
    return b;
}
void VDPGiveByte(uint8_t b) {
    while (fromIn - fromOut >= MOST_FROM) VDPWait();
    fromVDP[fromIn % FROM_VDP] = b;fromIn++;
}

bool VDPIsReady(void) { return toIn - toOut < MOST_TO - 64 && resetsAsked == resetsDone; }
int VDPReceive(void) {
    if (fromIn == fromOut) return -1;
    const uint8_t b = fromVDP[fromOut % FROM_VDP];
    fromOut++;
    return b;
}

uint32_t VDPMilliseconds(void) { return milliseconds; }
void VDPReset(void) { resetsAsked++; }
void VDPAskForReset(void) { resetsAsked++;_CheckReset(); }
int VDPGetRate(void) { return (vdpNow != nullptr) ? vdpNow->rate : 60; }
void VDPVerticalSync(void) { if (vdpNow != nullptr) vdpNow->frameCounter = vdpNow->frameCounter + 1; }

// *******************************************************************************************
//
//                                             Its sound
//
// *******************************************************************************************

#define SOUND       (16384)                                                         // A power of 2 : a second, or so

static int16_t sound[SOUND];
static std::atomic<uint32_t> soundIn,soundOut;

int VDPSoundReady(void) { return soundIn - soundOut; }
int VDPTakeSound(int16_t *to,int count) {
    int n = 0;
    while (n < count && soundOut != soundIn) { to[n++] = sound[soundOut % SOUND];soundOut++; }
    return n;
}

/**
 * @brief      Every millisecond, or as many as it has been : notes change, and that much sound is made.
 */
static void _Tick(void) {
    static int part = 0;
    const uint32_t now = milliseconds;
    if (now == ticked) return;
    const int passed = (now - ticked > 100) ? 100 : now - ticked;
    ticked = now;
    if (!isRunning) return;
    VDPSoundTick();
    part += VDPSoundRate() * passed;
    int16_t block[128];
    for (int left = part / 1000;left > 0;) {
        const int n = (left > 128) ? 128 : left;
        if (vdpSound != nullptr) vdpSound->make(block,n); else memset(block,0,n * 2);
        for (int i = 0;i < n && soundIn - soundOut < SOUND;i++) { sound[soundIn % SOUND] = block[i];soundIn++; }
        left -= n;
    }
    part %= 1000;
}

#ifdef RUNTIME

// *******************************************************************************************
//
//                                               The PC
//
// *******************************************************************************************

#ifdef _WIN32
#include <windows.h>
static void *outside = nullptr,*inside = nullptr;
static void WINAPI _Start(void *) { _Forever(); }
static bool _Create(void) { outside = ConvertThreadToFiber(nullptr);inside = CreateFiber(STACK_SIZE,_Start,nullptr);return inside != nullptr; }
static void _GoIn(void) { SwitchToFiber(inside); }
static void _GoOut(void) { SwitchToFiber(outside); }
#else
#include <ucontext.h>
static ucontext_t outside,inside;
static bool _Create(void) {
    void *stack = malloc(STACK_SIZE);
    if (stack == nullptr || getcontext(&inside) != 0) return false;
    inside.uc_stack.ss_sp = stack;inside.uc_stack.ss_size = STACK_SIZE;inside.uc_link = nullptr;
    makecontext(&inside,_Forever,0);
    return true;
}
static void _GoIn(void) { swapcontext(&outside,&inside); }
static void _GoOut(void) { swapcontext(&inside,&outside); }
#endif

bool VDPInitialise(void) { return _Create(); }
void VDPRunTo(uint64_t microseconds) { milliseconds = microseconds / 1000;_GoIn(); }
void VDPSend(uint8_t b) { if (toIn - toOut < TO_VDP) { toVDP[toIn % TO_VDP] = b;toIn++; } }
void VDPService(void) { _CheckReset(); }
void VDPWait(void) { _CheckReset();_Tick();_GoOut();_CheckReset(); }
bool VDPIsDrawing(void) { return false; }
bool VDPIsDrawingTask(void) { return true; }
bool VDPDraw(bool all) { VDPMakePicture(all);return true; }

#else

// *******************************************************************************************
//
//                                              The board
//
// *******************************************************************************************

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define CORE        (1)
#define PRIORITY    (4)
#define STACK_BYTES (16 * 1024)

static TaskHandle_t task = nullptr;
static std::atomic<bool> isAsleep;

static void _Task(void *) { _Forever(); }
bool VDPInitialise(void) { return xTaskCreatePinnedToCore(_Task,"vdp",STACK_BYTES,nullptr,PRIORITY,&task,CORE) == pdPASS; }

static void _Wake(void) { if (isAsleep.exchange(false)) xTaskNotifyGive(task); }
void VDPRunTo(uint64_t microseconds) {
    const uint32_t now = microseconds / 1000;
    if (now != milliseconds) { milliseconds = now;_Wake(); }
}
void VDPSend(uint8_t b) { if (toIn - toOut < TO_VDP) { toVDP[toIn % TO_VDP] = b;toIn++;_Wake(); } }
bool VDPDraw(bool all) {
    if (isDrawWanted) { if (all) isDrawAll = true;return false; }
    if (all) isDrawAll = true;
    isDrawWanted = true;
    _Wake();
    return true;
}

bool VDPIsDrawing(void) { return isDrawWanted; }
bool VDPIsDrawingTask(void) { return xTaskGetCurrentTaskHandle() == task; }

void VDPService(void) {
    if (isDrawWanted) { VDPMakePicture(isDrawAll.exchange(false));isDrawWanted = false; }
    _Tick();
    _CheckReset();
}

void VDPWait(void) {
    VDPService();
    isAsleep = true;
    if (VDPBytesWaiting() == 0 && !isDrawWanted) ulTaskNotifyTake(pdTRUE,1);
    isAsleep = false;
    VDPService();
}

#endif
