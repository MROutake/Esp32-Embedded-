#pragma once
// Einstiegspunkt fuer Anwendungen. Statt setup()/loop() schreibt man eine
// normale C++-Klasse, die von emb::App erbt, und schliesst mit EMB_APP(Klasse).
//
//   auf dem ESP32:  setup()/loop() werden erzeugt, Board = ArduinoBoard
//   auf dem PC:     main() wird erzeugt, Board = SimBoard (virtuelle Zeit)
//                   ./program --ms 5000 --vcd trace.vcd
//
// Bibliotheken binden diese Datei NICHT ein, nur die eine Anwendungsdatei.

#include "emb/Board.h"

#ifdef ARDUINO
#include "emb/arduino/ArduinoBoard.h"

#ifndef EMB_SERIAL_BAUD
#define EMB_SERIAL_BAUD 115200
#endif

#define EMB_APP(AppClass)                 \
    static emb::ArduinoBoard emb_board_;  \
    static AppClass emb_app_(emb_board_); \
    void setup() {                        \
        emb_board_.begin(EMB_SERIAL_BAUD); \
        emb_app_.setup();                 \
    }                                     \
    void loop() { emb_app_.loop(); }

#else
#include "emb/sim/SimBoard.h"

#define EMB_APP(AppClass)                                  \
    int main(int argc, char** argv) {                      \
        emb::SimBoard sim;                                 \
        AppClass app(sim);                                 \
        return emb::runSimulation(sim, app, argc, argv);   \
    }

#endif
