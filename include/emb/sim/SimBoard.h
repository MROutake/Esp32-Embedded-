#pragma once
// PC-Simulation: ein Fake-ESP32 mit Zustand. Kein Arduino.h, normales C++17.
//
//  - virtuelle Zeit: delayMs(500) zaehlt nur die Uhr hoch (oder schlaeft im Echtzeit-Modus)
//  - Pin-Tabelle: Modus, Ausgangspegel, von aussen eingespeiste Eingaenge
//  - Drehbuch: sim.at(1200, [&]{ sim.setInput(BTN, Level::Low); })
//  - Protokoll aller Pegelwechsel, als Text oder VCD-Datei (PulseView, GTKWave)
//  - Listener, an die sich simulierte Bauteile haengen (siehe Sim595.h)

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "emb/Board.h"

namespace emb {

class SimBoard;

struct PinChange {
    uint64_t timeUs;
    uint8_t pin;
    Level level;
};

class SimClock : public IClock {
public:
    uint32_t millis() override { return static_cast<uint32_t>(nowUs_ / 1000); }
    uint32_t micros() override { return static_cast<uint32_t>(nowUs_); }
    void delayMs(uint32_t ms) override { advanceUs(static_cast<uint64_t>(ms) * 1000); }
    void delayUs(uint32_t us) override { advanceUs(us); }

    uint64_t nowUs() const { return nowUs_; }
    // Zeit vorspulen; faellige Drehbuch-Ereignisse laufen dabei in Zeitreihenfolge.
    void advanceUs(uint64_t us);
    // true: delay schlaeft zusaetzlich wirklich (zum Zuschauen).
    void setRealtime(bool on) { realtime_ = on; }

    void schedule(uint64_t atUs, std::function<void()> fn);

private:
    struct Event {
        uint64_t atUs;
        uint64_t seq;
        std::function<void()> fn;
    };
    uint64_t nowUs_ = 0;
    uint64_t seq_ = 0;
    bool realtime_ = false;
    std::vector<Event> events_;
};

class SimGpio : public IGpio {
public:
    using Listener = std::function<void(uint8_t pin, Level level)>;

    explicit SimGpio(SimClock& clock) : clock_(clock) {}

    void mode(uint8_t pin, PinMode m) override;
    void write(uint8_t pin, Level level) override;
    Level read(uint8_t pin) override;

    // Von aussen: Taster, Sensor-Ausgang usw. treibt den Pin.
    void setInput(uint8_t pin, Level level);
    void releaseInput(uint8_t pin);  // nicht mehr getrieben -> Pullup/Pulldown/Low

    PinMode modeOf(uint8_t pin) const { return pins_[pin].mode; }
    Level outputOf(uint8_t pin) const { return pins_[pin].out; }

    void onChange(Listener l) { listeners_.push_back(std::move(l)); }
    const std::vector<PinChange>& trace() const { return trace_; }
    void clearTrace() { trace_.clear(); }

private:
    struct Pin {
        PinMode mode = PinMode::Input;
        Level out = Level::Low;
        bool driven = false;
        Level ext = Level::Low;
    };
    Level levelOf(const Pin& p) const;
    void record(uint8_t pin, Level before, Level after);

    SimClock& clock_;
    std::array<Pin, 256> pins_{};
    std::vector<Listener> listeners_;
    std::vector<PinChange> trace_;
};

class SimAnalog : public IAnalog {
public:
    void setMilliVolts(uint8_t pin, uint32_t mv) { mv_[pin] = mv; }
    uint16_t readRaw(uint8_t pin) override {
        uint32_t raw = mv_[pin] * 4095UL / 3300UL;
        return static_cast<uint16_t>(raw > 4095 ? 4095 : raw);
    }
    uint32_t readMilliVolts(uint8_t pin) override { return mv_[pin]; }

private:
    std::array<uint32_t, 256> mv_{};
};

class SimPwm : public IPwm {
public:
    bool attach(uint8_t pin, uint32_t freqHz, uint8_t resolutionBits) override {
        freq_[pin] = freqHz;
        bits_[pin] = resolutionBits;
        return true;
    }
    void write(uint8_t pin, uint32_t duty) override { duty_[pin] = duty; }

    uint32_t dutyOf(uint8_t pin) const { return duty_[pin]; }
    uint32_t freqOf(uint8_t pin) const { return freq_[pin]; }
    // Tastgrad 0.0 .. 1.0
    double ratioOf(uint8_t pin) const {
        return bits_[pin] ? double(duty_[pin]) / double((1UL << bits_[pin]) - 1) : 0.0;
    }

private:
    std::array<uint32_t, 256> duty_{};
    std::array<uint32_t, 256> freq_{};
    std::array<uint8_t, 256> bits_{};
};

class SimLog : public ILog {
public:
    void print(const char* text) override;
    void setEcho(bool on) { echo_ = on; }  // zusaetzlich auf stdout ausgeben
    const std::string& text() const { return buffer_; }
    void clear() { buffer_.clear(); }

private:
    bool echo_ = false;
    std::string buffer_;
};

class SimBoard : public Board {
public:
    SimBoard() : gpio_(clock_) {}

    IGpio& gpio() override { return gpio_; }
    IClock& clock() override { return clock_; }
    IAnalog& analog() override { return analog_; }
    IPwm& pwm() override { return pwm_; }
    ILog& log() override { return log_; }

    // Direkter Zugriff auf die Sim-Seite (Eingaben setzen, Zustand pruefen).
    SimGpio& simGpio() { return gpio_; }
    SimClock& simClock() { return clock_; }
    SimAnalog& simAnalog() { return analog_; }
    SimPwm& simPwm() { return pwm_; }
    SimLog& simLog() { return log_; }

    // Kurzformen fuers Drehbuch
    void at(uint32_t ms, std::function<void()> fn) {
        clock_.schedule(static_cast<uint64_t>(ms) * 1000, std::move(fn));
    }
    void setInput(uint8_t pin, Level level) { gpio_.setInput(pin, level); }
    void advanceMs(uint32_t ms) { clock_.delayMs(ms); }

    // App laufen lassen, bis die virtuelle Zeit durchMs erreicht.
    // Ruft loop() nie Warte-Funktionen auf, rueckt die Zeit je Durchlauf um idleTickUs vor.
    void run(App& app, uint32_t durationMs, uint32_t idleTickUs = 1000);

    // Pegelwechsel als Text bzw. als VCD-Datei fuer PulseView/GTKWave.
    std::string traceText() const;
    bool dumpVcd(const std::string& path) const;

private:
    SimClock clock_;
    SimGpio gpio_;
    SimAnalog analog_;
    SimPwm pwm_;
    SimLog log_;
};

// Fuer EMB_APP auf dem PC: Argumente auswerten (--ms, --realtime, --vcd, --quiet) und laufen lassen.
int runSimulation(SimBoard& sim, App& app, int argc, char** argv);

}  // namespace emb
