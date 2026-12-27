// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      HardwareSerial.h
//      Purpose :   The serial ports, one of which is the eZ80
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "Stream.h"

#define SERIAL_8N1              (0)
#define HW_FLOWCTRL_RTS         (1)
#define HW_FLOWCTRL_CTS_RTS     (3)

class HardwareSerial : public Stream {
    public:
        HardwareSerial(int number) : isLink(number == 2) { }
        void begin(int baud,int format,int rx,int tx) { }
        void end() { }
        void setRxBufferSize(int size) { }
        void setPins(int rx,int tx,int cts,int rts) { }
        void setHwFlowCtrlMode(int mode,int threshold) { }
        int available() { if (!isLink) return 0;const int n = VDPBytesWaiting();if (n == 0) VDPWait();return n; }
        int read() { if (!isLink) return -1;const int b = VDPTakeByte();if (b < 0) VDPWait();return b; }
        int peek() { return isLink ? VDPPeekByte() : -1; }
        size_t write(uint8_t b) { if (isLink) VDPGiveByte(b);return 1; }
        static void operator delete(void *) { }                                     // The firmware gives it to a shared_ptr, but it is a global.
    private:
        const bool isLink;
};
extern HardwareSerial Serial2;
