#pragma once
// CppUTest-Mock: jede Methode meldet ihren Aufruf an mock("<port>").
// Der Test legt vorher fest, welche Aufrufe erwartet werden und was zurueckkommt.
// Nur in Tests einbinden (braucht CppUTestExt).
//
//   mock("gpio").expectOneCall("write").withIntParameter("pin", 2).withIntParameter("level", 1);
//   mock("gpio").expectOneCall("read").withIntParameter("pin", 4).andReturnValue(1);
//   mock("clock").ignoreOtherCalls();   // Warte-Aufrufe nicht pruefen
//
// Parameter: pin, level (0/1), mode (PinMode als int), ms, us, freq, bits, duty, text.

#include <CppUTestExt/MockSupport.h>

#include "emb/Board.h"

namespace emb {

class MockGpio : public IGpio {
public:
    void mode(uint8_t pin, PinMode m) override {
        mock("gpio").actualCall("mode").withIntParameter("pin", pin).withIntParameter("mode", int(m));
    }
    void write(uint8_t pin, Level level) override {
        mock("gpio").actualCall("write").withIntParameter("pin", pin).withIntParameter("level", int(level));
    }
    Level read(uint8_t pin) override {
        return toLevel(mock("gpio").actualCall("read").withIntParameter("pin", pin).returnIntValueOrDefault(0) != 0);
    }
};

class MockClock : public IClock {
public:
    uint32_t millis() override { return mock("clock").actualCall("millis").returnUnsignedIntValueOrDefault(0); }
    uint32_t micros() override { return mock("clock").actualCall("micros").returnUnsignedIntValueOrDefault(0); }
    void delayMs(uint32_t ms) override {
        mock("clock").actualCall("delayMs").withUnsignedIntParameter("ms", ms);
    }
    void delayUs(uint32_t us) override {
        mock("clock").actualCall("delayUs").withUnsignedIntParameter("us", us);
    }
};

class MockAnalog : public IAnalog {
public:
    uint16_t readRaw(uint8_t pin) override {
        return static_cast<uint16_t>(
            mock("analog").actualCall("readRaw").withIntParameter("pin", pin).returnUnsignedIntValueOrDefault(0));
    }
    uint32_t readMilliVolts(uint8_t pin) override {
        return mock("analog").actualCall("readMilliVolts").withIntParameter("pin", pin).returnUnsignedIntValueOrDefault(0);
    }
};

class MockPwm : public IPwm {
public:
    bool attach(uint8_t pin, uint32_t freqHz, uint8_t resolutionBits) override {
        return mock("pwm")
            .actualCall("attach")
            .withIntParameter("pin", pin)
            .withUnsignedIntParameter("freq", freqHz)
            .withIntParameter("bits", resolutionBits)
            .returnBoolValueOrDefault(true);
    }
    void write(uint8_t pin, uint32_t duty) override {
        mock("pwm").actualCall("write").withIntParameter("pin", pin).withUnsignedIntParameter("duty", duty);
    }
};

class MockLog : public ILog {
public:
    void print(const char* text) override { mock("log").actualCall("print").withStringParameter("text", text); }
};

class MockBoard : public Board {
public:
    IGpio& gpio() override { return gpio_; }
    IClock& clock() override { return clock_; }
    IAnalog& analog() override { return analog_; }
    IPwm& pwm() override { return pwm_; }
    ILog& log() override { return log_; }

private:
    MockGpio gpio_;
    MockClock clock_;
    MockAnalog analog_;
    MockPwm pwm_;
    MockLog log_;
};

}  // namespace emb
