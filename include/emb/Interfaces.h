#pragma once
// Die Ports: alles, was "fest am Chip haengt", als abstrakte Interfaces.
// Diese Datei kennt kein Arduino.h und kompiliert ueberall (ESP32, PC, Tests).
// Bibliotheken nehmen nur die Interfaces, die sie wirklich brauchen.

#include <stdint.h>

namespace emb {

enum class PinMode : uint8_t { Input, Output, InputPullup, InputPulldown };
enum class Level : uint8_t { Low = 0, High = 1 };

inline Level toLevel(bool high) { return high ? Level::High : Level::Low; }
inline Level invert(Level l) { return l == Level::High ? Level::Low : Level::High; }

// Digitale Pins: schalten, lesen.
class IGpio {
public:
    virtual ~IGpio() = default;
    virtual void mode(uint8_t pin, PinMode m) = 0;
    virtual void write(uint8_t pin, Level level) = 0;
    virtual Level read(uint8_t pin) = 0;

    // Bequemlichkeit, baut nur auf den drei Methoden oben auf.
    void high(uint8_t pin) { write(pin, Level::High); }
    void low(uint8_t pin) { write(pin, Level::Low); }
    void toggle(uint8_t pin) { write(pin, invert(read(pin))); }
    bool isHigh(uint8_t pin) { return read(pin) == Level::High; }
};

// Zeit: Uhr und Warten.
class IClock {
public:
    virtual ~IClock() = default;
    virtual uint32_t millis() = 0;
    virtual uint32_t micros() = 0;
    virtual void delayMs(uint32_t ms) = 0;
    virtual void delayUs(uint32_t us) = 0;
};

// Analoge Eingaenge (ADC).
class IAnalog {
public:
    virtual ~IAnalog() = default;
    virtual uint16_t readRaw(uint8_t pin) = 0;         // 0..4095 auf dem ESP32
    virtual uint32_t readMilliVolts(uint8_t pin) = 0;
};

// PWM, z.B. LEDs dimmen.
class IPwm {
public:
    virtual ~IPwm() = default;
    virtual bool attach(uint8_t pin, uint32_t freqHz, uint8_t resolutionBits) = 0;
    virtual void write(uint8_t pin, uint32_t duty) = 0;  // 0 .. 2^bits-1
};

// Textausgabe (auf dem ESP: Serial).
class ILog {
public:
    virtual ~ILog() = default;
    virtual void print(const char* text) = 0;
    void println(const char* text) { print(text); print("\n"); }
};

}  // namespace emb
