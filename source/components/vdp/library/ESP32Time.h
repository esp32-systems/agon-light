// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ESP32Time.h
//      Purpose :   The time of day
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <time.h>
#include "Arduino.h"

class ESP32Time {
    public:
        ESP32Time(long offset = 0) { }
        void setTime(int second,int minute,int hour,int day,int month,int year,int ms = 0) {
            struct tm t = { };
            t.tm_sec = second;t.tm_min = minute;t.tm_hour = hour;t.tm_mday = day;t.tm_mon = month - 1;t.tm_year = year - 1900;t.tm_isdst = -1;
            adjust = (long long)mktime(&t) - time(NULL);
        }
        int getSecond() { return _Now().tm_sec; }
        int getMinute() { return _Now().tm_min; }
        int getHour(bool is24) { return is24 ? _Now().tm_hour : (_Now().tm_hour + 11) % 12 + 1; }
        int getDay() { return _Now().tm_mday; }
        int getDayofWeek() { return _Now().tm_wday; }
        int getDayofYear() { return _Now().tm_yday; }
        int getMonth() { return _Now().tm_mon; }                                    // 0 to 11, though it is set with 1 to 12
        int getYear() { return _Now().tm_year + 1900; }
        int getMillis() { return millis() % 1000; }
    private:
        long long adjust = 0;
        struct tm _Now() { const time_t t = time(NULL) + adjust;const struct tm *p = localtime(&t);struct tm none = { };return p ? *p : none; }
};
