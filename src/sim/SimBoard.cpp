// PC-Simulation. Wird auf dem ESP nicht gebaut (dort ist ARDUINO definiert).
#ifndef ARDUINO

#include "emb/sim/SimBoard.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>

namespace emb {

// --- Uhr und Drehbuch --------------------------------------------------------

void SimClock::schedule(uint64_t atUs, std::function<void()> fn) {
    events_.push_back({atUs, seq_++, std::move(fn)});
}

void SimClock::advanceUs(uint64_t us) {
    const uint64_t target = nowUs_ + us;
    for (;;) {
        auto next = std::min_element(events_.begin(), events_.end(), [](const Event& a, const Event& b) {
            return a.atUs != b.atUs ? a.atUs < b.atUs : a.seq < b.seq;
        });
        if (next == events_.end() || next->atUs > target) break;
        std::function<void()> fn = std::move(next->fn);
        if (next->atUs > nowUs_) nowUs_ = next->atUs;
        events_.erase(next);
        fn();
    }
    nowUs_ = target;
    if (realtime_ && us > 0) std::this_thread::sleep_for(std::chrono::microseconds(us));
}

// --- GPIO --------------------------------------------------------------------

Level SimGpio::levelOf(const Pin& p) const {
    if (p.mode == PinMode::Output) return p.out;
    if (p.driven) return p.ext;
    return p.mode == PinMode::InputPullup ? Level::High : Level::Low;
}

void SimGpio::record(uint8_t pin, Level before, Level after) {
    if (before == after) return;
    trace_.push_back({clock_.nowUs(), pin, after});
    for (auto& l : listeners_) l(pin, after);
}

void SimGpio::mode(uint8_t pin, PinMode m) {
    Level before = levelOf(pins_[pin]);
    pins_[pin].mode = m;
    record(pin, before, levelOf(pins_[pin]));
}

void SimGpio::write(uint8_t pin, Level level) {
    // Wie beim echten Chip: auch an einem Eingang wird das Ausgangsregister gesetzt,
    // sichtbar wird es erst als Output.
    Level before = levelOf(pins_[pin]);
    pins_[pin].out = level;
    record(pin, before, levelOf(pins_[pin]));
}

Level SimGpio::read(uint8_t pin) { return levelOf(pins_[pin]); }

void SimGpio::setInput(uint8_t pin, Level level) {
    Level before = levelOf(pins_[pin]);
    pins_[pin].driven = true;
    pins_[pin].ext = level;
    record(pin, before, levelOf(pins_[pin]));
}

void SimGpio::releaseInput(uint8_t pin) {
    Level before = levelOf(pins_[pin]);
    pins_[pin].driven = false;
    record(pin, before, levelOf(pins_[pin]));
}

// --- Log ---------------------------------------------------------------------

void SimLog::print(const char* text) {
    buffer_ += text;
    if (echo_) std::fputs(text, stdout);
}

// --- Board -------------------------------------------------------------------

void SimBoard::run(App& app, uint32_t durationMs, uint32_t idleTickUs) {
    const uint64_t endUs = clock_.nowUs() + static_cast<uint64_t>(durationMs) * 1000;
    app.setup();
    while (clock_.nowUs() < endUs) {
        const uint64_t before = clock_.nowUs();
        app.loop();
        if (clock_.nowUs() == before) clock_.advanceUs(idleTickUs);
    }
}

std::string SimBoard::traceText() const {
    std::string out;
    char line[64];
    for (const auto& c : gpio_.trace()) {
        std::snprintf(line, sizeof line, "%10.3f ms  GPIO%-3u -> %s\n", c.timeUs / 1000.0, c.pin,
                      c.level == Level::High ? "HIGH" : "LOW");
        out += line;
    }
    return out;
}

bool SimBoard::dumpVcd(const std::string& path) const {
    std::ofstream f(path);
    if (!f) return false;

    std::vector<uint8_t> pins;
    for (const auto& c : gpio_.trace())
        if (std::find(pins.begin(), pins.end(), c.pin) == pins.end()) pins.push_back(c.pin);
    std::sort(pins.begin(), pins.end());

    // VCD-Kennungen: druckbare Zeichen ab '!'
    auto id = [&](uint8_t pin) {
        size_t i = std::find(pins.begin(), pins.end(), pin) - pins.begin();
        return std::string(1, static_cast<char>('!' + i));
    };

    f << "$timescale 1us $end\n$scope module esp32 $end\n";
    for (uint8_t p : pins) f << "$var wire 1 " << id(p) << " GPIO" << unsigned(p) << " $end\n";
    f << "$upscope $end\n$enddefinitions $end\n#0\n$dumpvars\n";
    for (uint8_t p : pins) f << "0" << id(p) << "\n";
    f << "$end\n";

    uint64_t last = UINT64_MAX;
    for (const auto& c : gpio_.trace()) {
        if (c.timeUs != last) {
            f << "#" << c.timeUs << "\n";
            last = c.timeUs;
        }
        f << (c.level == Level::High ? "1" : "0") << id(c.pin) << "\n";
    }
    return true;
}

int runSimulation(SimBoard& sim, App& app, int argc, char** argv) {
    uint32_t durationMs = 10000;
    bool quiet = false;
    const char* vcd = nullptr;

    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--ms") && i + 1 < argc) {
            durationMs = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
        } else if (!std::strcmp(argv[i], "--realtime")) {
            sim.simClock().setRealtime(true);
        } else if (!std::strcmp(argv[i], "--vcd") && i + 1 < argc) {
            vcd = argv[++i];
        } else if (!std::strcmp(argv[i], "--quiet")) {
            quiet = true;
        } else {
            std::printf("Aufruf: %s [--ms DAUER] [--realtime] [--vcd DATEI] [--quiet]\n", argv[0]);
            return 2;
        }
    }

    sim.simLog().setEcho(true);
    if (!quiet) {
        SimClock& clk = sim.simClock();
        sim.simGpio().onChange([&clk](uint8_t pin, Level level) {
            std::printf("[%10.3f ms] GPIO%-3u -> %s\n", clk.nowUs() / 1000.0, pin,
                        level == Level::High ? "HIGH" : "LOW");
        });
    }

    sim.run(app, durationMs);

    if (vcd) {
        if (!sim.dumpVcd(vcd)) {
            std::fprintf(stderr, "VCD-Datei %s konnte nicht geschrieben werden\n", vcd);
            return 1;
        }
        std::printf("VCD geschrieben: %s\n", vcd);
    }
    return 0;
}

}  // namespace emb

#endif  // !ARDUINO
