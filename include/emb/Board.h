#pragma once
// Fassade: ein Board buendelt alle Ports. Echte Hardware, Mock und Simulation
// sind jeweils ein Board. Code, der ein Board& nimmt, merkt den Unterschied nicht.

#include "emb/Interfaces.h"

namespace emb {

class Board {
public:
    virtual ~Board() = default;
    virtual IGpio& gpio() = 0;
    virtual IClock& clock() = 0;
    virtual IAnalog& analog() = 0;
    virtual IPwm& pwm() = 0;
    virtual ILog& log() = 0;
};

// Eine Anwendung: das, was sonst in setup()/loop() steht, als normale Klasse.
class App {
public:
    explicit App(Board& board) : board_(board) {}
    virtual ~App() = default;
    virtual void setup() = 0;
    virtual void loop() = 0;

protected:
    Board& board() { return board_; }
    IGpio& gpio() { return board_.gpio(); }
    IClock& clock() { return board_.clock(); }
    IAnalog& analog() { return board_.analog(); }
    IPwm& pwm() { return board_.pwm(); }
    ILog& log() { return board_.log(); }

private:
    Board& board_;
};

}  // namespace emb
