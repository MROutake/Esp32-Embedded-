// Beispiel: normales C++, kein Arduino.h, kein setup()/loop().
// Derselbe Code laeuft auf dem ESP32 und als Simulation auf dem PC.
//
//   ESP32:  in ein PlatformIO-Projekt als src/main.cpp kopieren, EmbeddedESP32 in lib_deps
//   PC:     siehe README, Abschnitt "Simulation auf dem PC"

#include <EmbeddedESP32.h>
#include <emb/Helpers.h>
#include <emb/Main.h>

// Eine "Bibliothek": kennt nur die Interfaces, nicht den ESP.
class Blinker {
public:
    Blinker(emb::IGpio& gpio, emb::IClock& clock, uint8_t pin, uint32_t periodMs)
        : gpio_(gpio), clock_(clock), pin_(pin), periodMs_(periodMs) {}

    void begin() {
        gpio_.mode(pin_, emb::PinMode::Output);
        gpio_.low(pin_);
    }
    void update() {
        if (interval_.elapsed(clock_, periodMs_)) gpio_.toggle(pin_);
    }

private:
    emb::IGpio& gpio_;
    emb::IClock& clock_;
    uint8_t pin_;
    uint32_t periodMs_;
    emb::Interval interval_;
};

// Die Anwendung: was sonst in setup()/loop() stuende.
class BlinkApp : public emb::App {
public:
    static constexpr uint8_t LED = 2;
    static constexpr uint8_t BUTTON = 0;  // BOOT-Taster, aktiv LOW

    explicit BlinkApp(emb::Board& board) : App(board), blinker_(board.gpio(), board.clock(), LED, 500) {}

    void setup() override {
        gpio().mode(BUTTON, emb::PinMode::InputPullup);
        blinker_.begin();
        log().println("Blink gestartet");
    }

    void loop() override {
        blinker_.update();
        bool pressed = !gpio().isHigh(BUTTON);
        if (pressed && !wasPressed_) log().println("Taster gedrueckt");
        wasPressed_ = pressed;
        clock().delayMs(10);
    }

private:
    Blinker blinker_;
    bool wasPressed_ = false;
};

EMB_APP(BlinkApp)
