// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      Stream.h
//      Purpose :   What the video processor's firmware uses of Arduino's streams
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "Arduino.h"

class Stream {
    public:
        virtual ~Stream() { }
        virtual int available() = 0;
        virtual int read() = 0;
        virtual int peek() = 0;
        virtual size_t write(uint8_t b) = 0;
        virtual size_t readBytes(char *to,size_t length) {
            size_t count = 0;
            uint32_t start = millis();
            while (count < length) {
                const int c = read();
                if (c >= 0) { to[count++] = c;start = millis();continue; }
                if (millis() - start >= wait) break;
                VDPWait();
            }
            return count;
        }
        virtual size_t readBytes(uint8_t *to,size_t length) { return readBytes((char *)to,length); }
        void setTimeout(uint32_t ms) { wait = ms; }
        size_t print(const char *text) { size_t n = 0;while (text[n] != '\0') write(text[n++]);return n; }
    protected:
        uint32_t wait = 1000;
};
