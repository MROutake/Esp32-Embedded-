#pragma once
// Reale Implementierung. Der Header selbst braucht kein Arduino.h -
// Arduino.h wird nur in src/arduino/ArduinoBoard.cpp eingebunden.
// Gebaut wird die .cpp nur, wenn ARDUINO definiert ist (also auf dem Board).

#include "emb/Board.h"

namespace emb {

class ArduinoGpio : public IGpio {
public:
    void mode(uint8_t pin, PinMode m) override;
    void write(uint8_t pin, Level level) override;
    Level read(uint8_t pin) override;
};

class ArduinoClock : public IClock {
public:
    uint32_t millis() override;
    uint32_t micros() override;
    void delayMs(uint32_t ms) override;
    void delayUs(uint32_t us) override;
};

class ArduinoAnalog : public IAnalog {
public:
    uint16_t readRaw(uint8_t pin) override;
    uint32_t readMilliVolts(uint8_t pin) override;
};

class ArduinoPwm : public IPwm {
public:
    bool attach(uint8_t pin, uint32_t freqHz, uint8_t resolutionBits) override;
    void write(uint8_t pin, uint32_t duty) override;
};

class ArduinoLog : public ILog {
public:
    void begin(uint32_t baud);
    void print(const char* text) override;
};

class ArduinoBoard : public Board {
public:
    // Startet Serial fuer log(). baud = 0: Serial nicht anfassen.
    void begin(uint32_t baud = 115200) {
        if (baud) log_.begin(baud);
    }

    IGpio& gpio() override { return gpio_; }
    IClock& clock() override { return clock_; }
    IAnalog& analog() override { return analog_; }
    IPwm& pwm() override { return pwm_; }
    ILog& log() override { return log_; }

private:
    ArduinoGpio gpio_;
    ArduinoClock clock_;
    ArduinoAnalog analog_;
    ArduinoPwm pwm_;
    ArduinoLog log_;
};

}  // namespace emb
