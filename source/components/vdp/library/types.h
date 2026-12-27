// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      types.h
//      Purpose :   Objects in the memory that there is a lot of, and numbers changed to other kinds
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "Arduino.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

//      The firmware's own types.h has parts of another program, with another licence. This does the same things, and is new.

template <typename T> class psram_allocator {
    public:
        using value_type = T;
        psram_allocator() = default;
        template <typename U> psram_allocator(const psram_allocator<U> &) { }
        T *allocate(size_t n) { return static_cast<T *>(VDPAllocate(n * sizeof(T))); }
        void deallocate(T *p,size_t) { free(p); }
        template <typename U> bool operator==(const psram_allocator<U> &) const { return true; }
        template <typename U> bool operator!=(const psram_allocator<U> &) const { return false; }
};

template <typename T,typename... A> std::shared_ptr<T> make_shared_psram(A &&... a) { return std::allocate_shared<T>(psram_allocator<T>(),std::forward<A>(a)...); }
//      A unique_ptr deletes it, so it has to be new's : and new is where the rest of it is.
template <typename T,typename... A> std::unique_ptr<T> make_unique_psram(A &&... a) { return std::unique_ptr<T>(new T(std::forward<A>(a)...)); }
template <typename T> std::unique_ptr<T[]> make_unique_psram_array(size_t n) { return std::unique_ptr<T[]>(new (std::nothrow) T[n]); }

static inline float vdpAsFloat(uint32_t v) { float f;memcpy(&f,&v,4);return f; }
static inline uint32_t vdpAsBits(float f) { uint32_t v;memcpy(&v,&f,4);return v; }

inline float float16ToFloat32(uint16_t h) {
    const float sign = (h & 0x8000) ? -1.0f : 1.0f;
    const int exponent = (h >> 10) & 31,part = h & 0x3FF;
    if (exponent == 31) return part ? NAN : sign * INFINITY;
    return sign * (exponent ? ldexpf(part + 1024,exponent - 25) : ldexpf(part,-24));
}

inline uint16_t float32ToFloat16(float f) {
    const uint16_t sign = (vdpAsBits(f) >> 16) & 0x8000;
    if (std::isnan(f)) return sign | 0x7E00;
    f = fabsf(f);
    if (f >= 65536.0f) return sign | 0x7C00;
    int exponent;
    frexpf(f,&exponent);                                                            // f is 0.5 to 1, times 2 to the exponent
    if (f < ldexpf(1,-14)) return sign | (uint16_t)ldexpf(f,24);
    return sign | ((exponent + 14) << 10) | ((uint16_t)ldexpf(f,11 - exponent) & 0x3FF);
}

//      Fixed : "shift" is how many bits are after the point (or before, if it is less than 0)
inline float convertValueToFloat(uint32_t raw,bool is16Bit,bool isFixed,int8_t shift) {
    if (isFixed) return ldexpf(is16Bit ? (float)(int16_t)raw : (float)(int32_t)raw,-shift);
    return is16Bit ? float16ToFloat32(raw) : vdpAsFloat(raw);
}

inline uint32_t convertFloatToValue(float f,bool is16Bit,bool isFixed,int8_t shift) {
    if (isFixed) { const int32_t v = (int32_t)ldexpf(f,shift);return is16Bit ? (uint16_t)v : (uint32_t)v; }
    return is16Bit ? float32ToFloat16(f) : vdpAsBits(f);
}

inline int32_t textToWord(const char *text) {                                       // -1 if it isn't a number, or is over 65535
    if (!isdigit((uint8_t)*text)) return -1;
    const long n = strtol(text,NULL,10);
    return (n < 65536) ? n : -1;
}

enum class KeyboardEvent { };
enum class MouseEvent { };

template <class... T> struct overloaded : T... { using T::operator()...; };         // For std::visit()
template <class... T> overloaded(T...) -> overloaded<T...>;
