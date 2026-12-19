// Die einzige Stelle im ganzen Baukasten, die Arduino.h einbindet.
#ifdef ARDUINO

#include <Arduino.h>

#include "emb/arduino/ArduinoBoard.h"

namespace emb {

// --- GPIO ------------------------------------------------------------------

void ArduinoGpio::mode(uint8_t pin, PinMode m) {
    switch (m) {
        case PinMode::Input:       ::pinMode(pin, INPUT); break;
        case PinMode::Output:      ::pinMode(pin, OUTPUT); break;
        case PinMode::InputPullup: ::pinMode(pin, INPUT_PULLUP); break;
        case PinMode::InputPulldown:
#ifdef INPUT_PULLDOWN
            ::pinMode(pin, INPUT_PULLDOWN);
#else
            ::pinMode(pin, INPUT);  // z.B. ESP8266/AVR: kein interner Pulldown
#endif
            break;
    }
}

void ArduinoGpio::write(uint8_t pin, Level level) {
    ::digitalWrite(pin, level == Level::High ? HIGH : LOW);
}

Level ArduinoGpio::read(uint8_t pin) {
    return toLevel(::digitalRead(pin) == HIGH);
}

// --- Zeit --------------------------------------------------------------------

uint32_t ArduinoClock::millis() { return ::millis(); }
uint32_t ArduinoClock::micros() { return ::micros(); }
void ArduinoClock::delayMs(uint32_t ms) { ::delay(ms); }
void ArduinoClock::delayUs(uint32_t us) { ::delayMicroseconds(us); }

// --- Analog ------------------------------------------------------------------

uint16_t ArduinoAnalog::readRaw(uint8_t pin) {
    return static_cast<uint16_t>(::analogRead(pin));
}

uint32_t ArduinoAnalog::readMilliVolts(uint8_t pin) {
#ifdef ARDUINO_ARCH_ESP32
    return ::analogReadMilliVolts(pin);  // kalibriert
#else
    return static_cast<uint32_t>(::analogRead(pin)) * 3300UL / 1023UL;  // grob
#endif
}

// --- PWM ---------------------------------------------------------------------

bool ArduinoPwm::attach(uint8_t pin, uint32_t freqHz, uint8_t resolutionBits) {
#if defined(ARDUINO_ARCH_ESP32) && defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    return ::ledcAttach(pin, freqHz, resolutionBits);  // Core 3.x: Kanal automatisch
#else
    // TODO Core 2.x (ledcSetup/ledcAttachPin) bzw. ESP8266 (analogWriteFreq/Range)
    (void)freqHz;
    (void)resolutionBits;
    ::pinMode(pin, OUTPUT);
    return true;
#endif
}

void ArduinoPwm::write(uint8_t pin, uint32_t duty) {
#if defined(ARDUINO_ARCH_ESP32) && defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ::ledcWrite(pin, duty);
#else
    ::analogWrite(pin, static_cast<int>(duty));
#endif
}

// --- Log ---------------------------------------------------------------------

void ArduinoLog::begin(uint32_t baud) { Serial.begin(baud); }
void ArduinoLog::print(const char* text) { Serial.print(text); }

}  // namespace emb

#endif  // ARDUINO
