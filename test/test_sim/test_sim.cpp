// Tests der PC-Simulation selbst - und Beispiel dafuer, wie man eine Bibliothek
// gegen die Simulation testet (Ergebnis statt einzelner Aufrufe pruefen).

#include <EmbeddedESP32.h>
#include <emb/Helpers.h>
#include <emb/sim/Sim595.h>
#include <emb/sim/SimBoard.h>

#include <CppUTest/TestHarness.h>

using emb::Level;
using emb::PinMode;

TEST_GROUP(SimGpio) {
    emb::SimBoard sim;
};

TEST(SimGpio, AusgangLiefertGeschriebenenPegel) {
    sim.gpio().mode(2, PinMode::Output);
    sim.gpio().high(2);
    CHECK_TRUE(sim.gpio().isHigh(2));
    sim.gpio().toggle(2);
    CHECK_FALSE(sim.gpio().isHigh(2));
}

TEST(SimGpio, PullupUndEingespeisterEingang) {
    sim.gpio().mode(0, PinMode::InputPullup);
    CHECK_TRUE(sim.gpio().isHigh(0));
    sim.setInput(0, Level::Low);
    CHECK_FALSE(sim.gpio().isHigh(0));
    sim.simGpio().releaseInput(0);
    CHECK_TRUE(sim.gpio().isHigh(0));
}

TEST(SimGpio, ProtokollEnthaeltZeitstempel) {
    sim.gpio().mode(2, PinMode::Output);
    sim.advanceMs(5);
    sim.gpio().high(2);
    const auto& t = sim.simGpio().trace();
    LONGS_EQUAL(1, t.size());
    LONGS_EQUAL(5000, t[0].timeUs);
    LONGS_EQUAL(2, t[0].pin);
}

TEST_GROUP(SimClock) {
    emb::SimBoard sim;
};

TEST(SimClock, DelayZaehltNurVirtuelleZeit) {
    sim.clock().delayMs(60000);  // eine Minute, dauert real nichts
    LONGS_EQUAL(60000, sim.clock().millis());
    sim.clock().delayUs(500);
    LONGS_EQUAL(60000500UL, sim.clock().micros());
}

TEST(SimClock, DrehbuchLaeuftZurRichtigenZeit) {
    sim.gpio().mode(0, PinMode::InputPullup);
    uint32_t firedAt = 0;
    sim.at(1200, [&] {
        sim.setInput(0, Level::Low);
        firedAt = sim.clock().millis();
    });
    sim.advanceMs(1000);
    CHECK_TRUE(sim.gpio().isHigh(0));
    sim.advanceMs(500);
    CHECK_FALSE(sim.gpio().isHigh(0));
    LONGS_EQUAL(1200, firedAt);
    LONGS_EQUAL(1500, sim.clock().millis());
}

TEST(SimClock, IntervalImSimuliertenAblauf) {
    emb::Interval iv;
    int ticks = 0;
    for (int i = 0; i < 1000; ++i) {  // 1000 x 10 ms = 10 s
        if (iv.elapsed(sim.clock(), 500)) ++ticks;
        sim.clock().delayMs(10);
    }
    LONGS_EQUAL(19, ticks);  // erster Aufruf startet nur den Zeitgeber
}

TEST_GROUP(SimApp) {
    emb::SimBoard sim;
};

namespace {
class CountingApp : public emb::App {
public:
    using App::App;
    int setups = 0, loops = 0;
    void setup() override { ++setups; gpio().mode(2, PinMode::Output); }
    void loop() override {
        ++loops;
        gpio().toggle(2);
        clock().delayMs(100);
    }
};
}  // namespace

TEST(SimApp, RunFuehrtSetupEinmalUndLoopBisZumEndeAus) {
    CountingApp app(sim);
    sim.run(app, 1000);
    LONGS_EQUAL(1, app.setups);
    LONGS_EQUAL(10, app.loops);
    LONGS_EQUAL(10, sim.simGpio().trace().size());
}

TEST(SimApp, AnalogUndPwmSindEinstellbar) {
    sim.simAnalog().setMilliVolts(34, 1650);
    LONGS_EQUAL(1650, sim.analog().readMilliVolts(34));
    LONGS_EQUAL(2047, sim.analog().readRaw(34));
    sim.pwm().attach(5, 5000, 8);
    sim.pwm().write(5, 255);
    DOUBLES_EQUAL(1.0, sim.simPwm().ratioOf(5), 1e-9);
}

TEST(SimApp, LogLandetImPuffer) {
    sim.log().println("hallo");
    STRCMP_EQUAL("hallo\n", sim.simLog().text().c_str());
}

TEST_GROUP(Sim595) {
    emb::SimBoard sim;
    static constexpr uint8_t DS = 23, SH = 18, ST = 19, MR = 22;
    void setup() override {
        for (uint8_t p : {DS, SH, ST, MR}) sim.gpio().mode(p, PinMode::Output);
        sim.gpio().high(MR);
    }
    void latch() {
        sim.gpio().high(ST);
        sim.gpio().low(ST);
    }
};

TEST(Sim595, EinChipZeigtGeschobenesByte) {
    emb::Sim595 chip(sim, {DS, SH, ST, MR});
    emb::shiftOut(sim.gpio(), DS, SH, emb::BitOrder::MsbFirst, 0xA5);
    LONGS_EQUAL(0, chip.outputs());  // noch nicht gelatcht
    latch();
    LONGS_EQUAL(0xA5, chip.outputs());
}

TEST(Sim595, ZweiChipsInKette) {
    emb::Sim595 chain(sim, {DS, SH, ST, MR}, 2);
    emb::shiftOut(sim.gpio(), DS, SH, emb::BitOrder::MsbFirst, 0x12);  // landet im zweiten Chip
    emb::shiftOut(sim.gpio(), DS, SH, emb::BitOrder::MsbFirst, 0x34);
    latch();
    LONGS_EQUAL(0x1234, chain.outputs());
}

TEST(Sim595, MasterResetLoeschtSchieberegister) {
    emb::Sim595 chip(sim, {DS, SH, ST, MR});
    emb::shiftOut(sim.gpio(), DS, SH, emb::BitOrder::MsbFirst, 0xFF);
    sim.gpio().low(MR);
    sim.gpio().high(MR);
    latch();
    LONGS_EQUAL(0, chip.outputs());
}
