#pragma once
// Simuliertes Bauteil: 74HC595-Schieberegister (auch mehrere in Kette).
// Haengt sich an die Pins einer SimBoard und rechnet mit, was an Q0..Qn anliegt.
// Damit testet man eine 595-Lib auf das Ergebnis statt auf einzelne Pin-Aufrufe.

#include "emb/sim/SimBoard.h"

namespace emb {

class Sim595 {
public:
    struct Pins {
        uint8_t data;      // DS
        uint8_t shiftClk;  // SH_CP
        uint8_t latchClk;  // ST_CP
        int16_t reset = -1;   // MR (aktiv LOW), -1 = nicht angeschlossen
        int16_t enable = -1;  // OE (aktiv LOW), -1 = fest an GND
    };

    Sim595(SimBoard& board, Pins pins, uint8_t chips = 1)
        : gpio_(board.simGpio()), pins_(pins), bits_(chips * 8u) {
        gpio_.onChange([this](uint8_t pin, Level level) { onPin(pin, level); });
    }

    // Was an den Ausgaengen anliegt (Bit N = Q_N ueber die ganze Kette).
    uint32_t outputs() const { return latched_; }
    bool outputsEnabled() { return pins_.enable < 0 || gpio_.read(uint8_t(pins_.enable)) == Level::Low; }
    uint32_t shiftRegister() const { return shift_; }

private:
    void onPin(uint8_t pin, Level level) {
        if (pins_.reset >= 0 && pin == pins_.reset && level == Level::Low) shift_ = 0;
        if (pins_.reset >= 0 && gpio_.read(uint8_t(pins_.reset)) == Level::Low) return;

        if (pin == pins_.shiftClk && level == Level::High) {
            // Neues Bit kommt an Q0, alles rueckt eine Stelle weiter.
            uint32_t mask = bits_ >= 32 ? 0xFFFFFFFFu : ((1u << bits_) - 1u);
            shift_ = ((shift_ << 1) | (gpio_.read(pins_.data) == Level::High ? 1u : 0u)) & mask;
        }
        if (pin == pins_.latchClk && level == Level::High) latched_ = shift_;
    }

    SimGpio& gpio_;
    Pins pins_;
    uint8_t bits_;
    uint32_t shift_ = 0;
    uint32_t latched_ = 0;
};

}  // namespace emb
