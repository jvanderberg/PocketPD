#ifndef LOGGER_H
#define LOGGER_H

#ifdef UNIT_TEST
// No-op logger for unit tests
class Logger {
public:
    static void print(const char*) {}
    static void print(int) {}
    static void print(unsigned long) {}
    static void print(float) {}
    static void print(double) {}
    static void println(const char*) {}
    static void println(int) {}
    static void println(unsigned long) {}
    static void println(float) {}
    static void println(double) {}
    static void println() {}

    template<typename... Args>
    static void printf(const char*, Args...) {}
};
#else
// Real logger using Serial for hardware
#include <Arduino.h>
class Logger {
public:
    static void print(const char* str) { Serial.print(str); }
    static void print(int val) { Serial.print(val); }
    static void print(unsigned long val) { Serial.print(val); }
    static void print(float val) { Serial.print(val); }
    static void print(double val) { Serial.print(val); }
    static void println(const char* str) { Serial.println(str); }
    static void println(int val) { Serial.println(val); }
    static void println(unsigned long val) { Serial.println(val); }
    static void println(float val) { Serial.println(val); }
    static void println(double val) { Serial.println(val); }
    static void println() { Serial.println(); }

    template<typename... Args>
    static void printf(const char* format, Args... args) {
        Serial.printf(format, args...);
    }
};
#endif

#endif // LOGGER_H
