// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      vdp_sound.cpp
//      Purpose :   The waves, and mixing them
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "vdp_local.h"

fabgl::SoundGenerator *vdpSound = nullptr;

namespace fabgl {

int SineWaveformGenerator::_At(uint32_t phase) {
    static int8_t sine[256];
    if (sine[64] == 0) for (int i = 0;i < 256;i++) sine[i] = (int8_t)lroundf(127 * sinf(i * 2 * 3.14159265f / 256));
    return sine[phase >> 24];
}

int NoiseWaveformGenerator::getSample() {
    noise = (noise >> 1) ^ (-(noise & 1) & 0xD0000001u);
    return ((int)(noise & 255) - 128) * volume() / 127;
}

/**
 * @brief      A 16 bit shift register, whose bits are made of four of it. It moves on "frequency" times 8 a second.
 */
void VICNoiseGenerator::setFrequency(int hertz) { frequency = hertz; }

int VICNoiseGenerator::getSample() {
    part += frequency * 8;
    while (part >= (uint32_t)sampleRate()) {
        part -= sampleRate();
        const int bit = ((shift >> 3) ^ (shift >> 12) ^ (shift >> 14) ^ (shift >> 15)) & 1;
        shift = (shift << 1) | bit;
        out = (shift & 0x80) ? 127 : -127;
    }
    return out * volume() / 127;
}

SoundGenerator::SoundGenerator(int r) : rate(r) { vdpSound = this; }
SoundGenerator::~SoundGenerator() { clear();if (vdpSound == this) vdpSound = nullptr; }

void SoundGenerator::attach(WaveformGenerator *w) {
    if (w == nullptr) return;
    detach(w);
    std::lock_guard<std::mutex> hold(lock);
    w->setSampleRate(rate);
    if (count < MOST) waves[count++] = w;
}

void SoundGenerator::detach(WaveformGenerator *w) {
    std::lock_guard<std::mutex> hold(lock);
    for (int i = 0;i < count;i++) if (waves[i] == w) { waves[i] = waves[--count];return; }
}

void SoundGenerator::clear() { std::lock_guard<std::mutex> hold(lock);count = 0; }

void SoundGenerator::make(int16_t *to,int samples) {
    memset(to,0,samples * 2);
    if (!isPlaying) return;
    std::lock_guard<std::mutex> hold(lock);
    for (;samples > 0;samples--) {
        int total = 0;
        for (int i = 0;i < count;i++) if (waves[i]->enabled()) total += waves[i]->getSample();
        total = total * loud * 256 / 127 / 2;
        *to++ = (total > 32767) ? 32767 : (total < -32768) ? -32768 : total;
    }
}

}
