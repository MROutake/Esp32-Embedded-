#pragma once
// Kleine Helfer, die nur auf den Interfaces aufbauen (Ersatz fuer Arduino-Funktionen
// wie shiftOut). Funktionieren damit auf Hardware, im Mock und in der Simulation.

#include "emb/Interfaces.h"

namespace emb {

enum class BitOrder : uint8_t { LsbFirst, MsbFirst };

// Wie Arduino shiftOut(): 8 Bits auf dataPin, je Bit ein Takt auf clockPin.
inline void shiftOut(IGpio& gpio, uint8_t dataPin, uint8_t clockPin, BitOrder order, uint8_t value) {
    for (uint8_t i = 0; i < 8; ++i) {
        uint8_t bit = order == BitOrder::MsbFirst ? (value >> (7 - i)) & 1u : (value >> i) & 1u;
        gpio.write(dataPin, toLevel(bit != 0));
        gpio.write(clockPin, Level::High);
        gpio.write(clockPin, Level::Low);
    }
}

// Nicht blockierender Zeitgeber: if (timer.elapsed(clock, 500)) { ... }
class Interval {
public:
    bool elapsed(IClock& clock, uint32_t periodMs) {
        uint32_t now = clock.millis();
        if (!started_) {
            started_ = true;
            last_ = now;
            return false;
        }
        if (now - last_ < periodMs) return false;
        last_ += periodMs;
        return true;
    }
    void reset() { started_ = false; }

private:
    bool started_ = false;
    uint32_t last_ = 0;
};

}  // namespace emb
