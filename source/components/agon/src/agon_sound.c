// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      agon_sound.c
//      Purpose :   The sound. The video processor makes it, and this plays it
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It makes so many samples a second (usually 16384), which wait in a ring (VDPTakeSound). AUDFill() is called by the sound's own
//      task, and goes through them slightly faster or slower to keep the ring about as full as it should be.
//

#include "common_module.h"
#include "agon_module.h"
#include "vdp_module.h"

#define BEHIND_MS       (40)                                                        // More than a frame
#define MOST_MS         (130)                                                       // Any more, and miss some out
#define MOST_CHANGE     (0.015f)

static int playedRate = 48000;
static int16_t a = 0,b = 0;                                                         // The one before, and the one after
static float part = 0.0f;

bool AUDInitialise(int sampleRate) { playedRate = sampleRate;return true; }

static inline int16_t _Next(float step) {
    part += step;
    while (part >= 1.0f) { part -= 1.0f;a = b;VDPTakeSound(&b,1); }
    return (int16_t)(a + (b - a) * part);
}

int AUDTake(int16_t *stereo,int most) {
    const float step = (float)VDPSoundRate() / playedRate;
    int count = 0;
    for (;count < most && VDPSoundReady() > 4;count++) { const int16_t s = _Next(step);*stereo++ = s;*stereo++ = s; }
    return count;
}

void AUDFill(int16_t *stereo,int frames) {
    static float average = 0.0f;
    static bool isWaiting = true;
    const int rate = VDPSoundRate(),usual = rate * BEHIND_MS / 1000;
    const int ready = VDPSoundReady();
    if (ready > rate * MOST_MS / 1000) { int16_t s;for (int i = ready - usual;i > 0;i--) VDPTakeSound(&s,1);average = usual; } // Faster than real
    if (isWaiting && ready >= usual) { isWaiting = false;average = usual; }
    average += ((float)ready - average) * 0.02f;
    float change = (average - usual) / usual * MOST_CHANGE * 2;
    change = (change > MOST_CHANGE) ? MOST_CHANGE : (change < -MOST_CHANGE) ? -MOST_CHANGE : change;
    const float step = (float)rate / playedRate * (1.0f + change);
    for (;frames > 0;frames--) {
        if (VDPSoundReady() < 4) isWaiting = true;
        const int16_t s = isWaiting ? 0 : _Next(step);
        *stereo++ = s;*stereo++ = s;
    }
}
