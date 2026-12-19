// Zeigt, wie eine Bibliothek mit dem CppUTest-Mock getestet wird:
// erwartete Aufrufe festlegen, Code ausfuehren, Erwartungen pruefen.

#include <EmbeddedESP32.h>
#include <emb/Helpers.h>

#include <emb/mock/MockBoard.h>
#include <CppUTest/TestHarness.h>

namespace {

// Beispiel-"Bibliothek" unter Test: Taster entprellt lesen.
class Button {
public:
    Button(emb::IGpio& gpio, emb::IClock& clock, uint8_t pin) : gpio_(gpio), clock_(clock), pin_(pin) {}
    void begin() { gpio_.mode(pin_, emb::PinMode::InputPullup); }
    // true, wenn zweimal im Abstand von 20 ms LOW gelesen wurde
    bool isPressed() {
        if (gpio_.isHigh(pin_)) return false;
        clock_.delayMs(20);
        return !gpio_.isHigh(pin_);
    }

private:
    emb::IGpio& gpio_;
    emb::IClock& clock_;
    uint8_t pin_;
};

}  // namespace

TEST_GROUP(MockGpio) {
    emb::MockBoard board;
    void teardown() override {
        mock().checkExpectations();
        mock().clear();
    }
};

TEST(MockGpio, BeginSetztPullup) {
    Button b(board.gpio(), board.clock(), 4);
    mock("gpio").expectOneCall("mode").withIntParameter("pin", 4).withIntParameter("mode", int(emb::PinMode::InputPullup));
    b.begin();
}

TEST(MockGpio, GedrueckterTasterWirdEntprellt) {
    Button b(board.gpio(), board.clock(), 4);
    mock("gpio").expectNCalls(2, "read").withIntParameter("pin", 4).andReturnValue(0);
    mock("clock").expectOneCall("delayMs").withUnsignedIntParameter("ms", 20);
    CHECK_TRUE(b.isPressed());
}

TEST(MockGpio, PrellenWirdIgnoriert) {
    Button b(board.gpio(), board.clock(), 4);
    mock("gpio").expectOneCall("read").withIntParameter("pin", 4).andReturnValue(0);
    mock("gpio").expectOneCall("read").withIntParameter("pin", 4).andReturnValue(1);
    mock("clock").ignoreOtherCalls();
    CHECK_FALSE(b.isPressed());
}

TEST(MockGpio, ShiftOutSchreibtMsbZuerst) {
    // Reihenfolge pruefen: fuer jedes Bit DATA, dann Takt HIGH/LOW.
    mock().strictOrder();
    const uint8_t DATA = 23, CLK = 18, value = 0x81;
    for (int i = 7; i >= 0; --i) {
        mock("gpio").expectOneCall("write").withIntParameter("pin", DATA).withIntParameter("level", (value >> i) & 1);
        mock("gpio").expectOneCall("write").withIntParameter("pin", CLK).withIntParameter("level", 1);
        mock("gpio").expectOneCall("write").withIntParameter("pin", CLK).withIntParameter("level", 0);
    }
    emb::shiftOut(board.gpio(), DATA, CLK, emb::BitOrder::MsbFirst, value);
}

TEST(MockGpio, PwmUndLogLassenSichPruefen) {
    mock("pwm").expectOneCall("attach").withIntParameter("pin", 5).withUnsignedIntParameter("freq", 5000).withIntParameter("bits", 8);
    mock("pwm").expectOneCall("write").withIntParameter("pin", 5).withUnsignedIntParameter("duty", 128);
    mock("log").expectOneCall("print").withStringParameter("text", "hallo");
    board.pwm().attach(5, 5000, 8);
    board.pwm().write(5, 128);
    board.log().print("hallo");
}

TEST(MockGpio, MillisLiefertVorgegebenenWert) {
    mock("clock").expectOneCall("millis").andReturnValue(1234u);
    LONGS_EQUAL(1234, board.clock().millis());
}
