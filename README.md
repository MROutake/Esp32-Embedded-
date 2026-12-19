# EmbeddedESP32

Gemeinsame Basis fuer alle eigenen Bibliotheken. Sie kapselt alles, was fest am
ESP32 haengt (Pins, Zeit, ADC, PWM, Serial), hinter abstrakten Interfaces.
`Arduino.h` wird **nur** in `src/arduino/ArduinoBoard.cpp` eingebunden; der Rest
(deine Libs, deine Anwendung) ist normales C++ und laeuft unveraendert

- auf dem **ESP32** (`ArduinoBoard`),
- in **CppUTest-Tests** mit Mocks (`MockBoard`),
- als **Simulation auf dem PC** (`SimBoard`, virtuelle Zeit, Pin-Protokoll, VCD-Export).

> Stand 0.1.0: erster Entwurf zum Anschauen. Nativ gebaut und getestet (18 Tests gruen),
> auf echter Hardware und mit `pio test` noch **nicht** ausprobiert.

## Aufbau

```
include/
  EmbeddedESP32.h        Sammel-Header fuer Libs (nur Interfaces)
  emb/Interfaces.h       IGpio, IClock, IAnalog, IPwm, ILog
  emb/Board.h            Board (buendelt alle Ports) + App (statt setup/loop)
  emb/Helpers.h          shiftOut, Interval (nicht blockierender Timer)
  emb/Main.h             EMB_APP(...) - erzeugt setup/loop oder main()
  emb/arduino/           ArduinoBoard (echte Hardware)
  emb/mock/MockBoard.h   CppUTest-Mocks
  emb/sim/SimBoard.h     PC-Simulation
  emb/sim/Sim595.h       simuliertes Bauteil 74HC595
src/arduino/ArduinoBoard.cpp   einzige Datei mit #include <Arduino.h>
src/sim/SimBoard.cpp           Simulation (nur ohne ARDUINO gebaut)
test/                          CppUTest + Runner fuer pio test
examples/blink/blink.cpp       Beispiel-Anwendung
```

Muster dahinter: Ports and Adapters (HAL), Dependency Injection ueber den
Konstruktor, Fassade (`Board`), Test Doubles (Mock und Fake/Simulation).

## Eine Bibliothek schreiben

Die Lib bindet nur `EmbeddedESP32.h` ein und bekommt die Ports im Konstruktor:

```cpp
#include <EmbeddedESP32.h>

class IC595 {
public:
    IC595(emb::IGpio& gpio, emb::IClock& clock) : gpio_(gpio), clock_(clock) {}
    void begin(uint8_t mr) {
        gpio_.mode(mr, emb::PinMode::Output);
        gpio_.low(mr);
        clock_.delayUs(5);
        gpio_.high(mr);
    }
private:
    emb::IGpio& gpio_;
    emb::IClock& clock_;
};
```

Statt `digitalWrite(pin, HIGH)` also `gpio_.write(pin, emb::Level::High)` bzw.
`gpio_.high(pin)`. Welche Implementierung dahinter steckt, entscheidet allein,
wer das Board anlegt.

## Eine Anwendung schreiben

Statt `setup()`/`loop()` eine Klasse, die von `emb::App` erbt:

```cpp
#include <emb/Main.h>

class MyApp : public emb::App {
public:
    using App::App;
    void setup() override { gpio().mode(2, emb::PinMode::Output); }
    void loop() override { gpio().toggle(2); clock().delayMs(500); }
};

EMB_APP(MyApp)
```

Auf dem ESP32 erzeugt `EMB_APP` die Arduino-Funktionen `setup()`/`loop()` mit
einem `ArduinoBoard` (Serial mit 115200 Baud, aenderbar ueber `-DEMB_SERIAL_BAUD=...`).
Auf dem PC erzeugt es `main()` mit einem `SimBoard`.

## Testen mit CppUTest-Mocks

```cpp
#include <emb/mock/MockBoard.h>
#include <CppUTest/TestHarness.h>

TEST_GROUP(IC595) {
    emb::MockBoard board;
    void teardown() override { mock().checkExpectations(); mock().clear(); }
};

TEST(IC595, BeginPulstReset) {
    mock().strictOrder();
    mock("gpio").expectOneCall("mode").withIntParameter("pin", 22).withIntParameter("mode", 1);
    mock("gpio").expectOneCall("write").withIntParameter("pin", 22).withIntParameter("level", 0);
    mock("clock").expectOneCall("delayUs").withUnsignedIntParameter("us", 5);
    mock("gpio").expectOneCall("write").withIntParameter("pin", 22).withIntParameter("level", 1);
    IC595 reg(board.gpio(), board.clock());
    reg.begin(22);
}
```

- Rueckgabewerte vorgeben: `mock("gpio").expectOneCall("read").withIntParameter("pin", 4).andReturnValue(1);`
- Warte-Aufrufe nicht pruefen: `mock("clock").ignoreOtherCalls();`
- Parameternamen: `pin`, `level`, `mode`, `ms`, `us`, `freq`, `bits`, `duty`, `text`.

Wichtig: in Testdateien erst die eigenen/STL-Header, **zuletzt** die CppUTest-Header
einbinden (CppUTest ueberschreibt `new` fuer die Leck-Suche).

## Testen gegen die Simulation

Statt Aufrufe zu pruefen, prueft man das Ergebnis:

```cpp
emb::SimBoard sim;
emb::Sim595 chip(sim, {/*DS*/23, /*SH_CP*/18, /*ST_CP*/19, /*MR*/22});
// ... Lib benutzt sim.gpio() ...
LONGS_EQUAL(0xA5, chip.outputs());
```

Was die Simulation kann:

| Funktion | Aufruf |
|---|---|
| Zeit vorspulen (ohne zu warten) | `sim.advanceMs(1000)`; jedes `delayMs` zaehlt nur virtuell |
| Eingang von aussen setzen | `sim.setInput(0, emb::Level::Low)` |
| Ereignis zu einem Zeitpunkt | `sim.at(1200, [&]{ sim.setInput(0, emb::Level::Low); })` |
| ADC-Wert vorgeben | `sim.simAnalog().setMilliVolts(34, 1650)` |
| PWM pruefen | `sim.simPwm().ratioOf(5)` |
| Serial-Ausgabe pruefen | `sim.simLog().text()` |
| Pegelwechsel ansehen | `sim.traceText()`, `sim.dumpVcd("x.vcd")` (PulseView/GTKWave) |
| App laufen lassen | `sim.run(app, 5000)` |

## Simulation auf dem PC

Eine `EMB_APP`-Anwendung als normales Programm bauen und starten:

```bash
g++ -std=gnu++17 -Iinclude examples/blink/blink.cpp src/sim/SimBoard.cpp -o blink
./blink --ms 2000 --vcd blink.vcd     # 2 s virtuelle Zeit, laeuft sofort durch
./blink --realtime                    # in Echtzeit zuschauen
```

```
[     0.000 ms] GPIO0   -> HIGH
Blink gestartet
[   500.000 ms] GPIO2   -> HIGH
[  1000.000 ms] GPIO2   -> LOW
```

## Tests ausfuehren

```bash
pio test -e native          # ueber PlatformIO (Runner: test/test_custom_runner.py)
```

Ohne PlatformIO, direkt mit g++:

```bash
g++ -std=gnu++17 -Iinclude test/test_sim/*.cpp src/sim/SimBoard.cpp -lCppUTest -lCppUTestExt -o t && ./t
```

CppUTest muss installiert sein (Arch: AUR `cpputest`, Debian/Ubuntu: `apt install cpputest`).

## Einbinden in andere Libs

```bash
cd Libs/Aktoren/IC595 && np lib add --lib EmbeddedESP32
```

## Offen / naechste Schritte

- Interrupts (`attachInterrupt`) als eigener Port
- Busse: I2C, SPI, UART/Stream (fuer Sensor-Libs und RJ45)
- PWM fuer arduino-esp32 Core 2.x und ESP8266 sauber umsetzen
- ggf. Mock und Simulation als eigene Libs nach `Libs/Mocs/` auslagern
- auf echter Hardware pruefen
