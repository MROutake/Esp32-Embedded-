#pragma once
// Sammel-Header fuer Bibliotheken: nur die Interfaces, kein Arduino.h.
// Eine Bibliothek nimmt im Konstruktor emb::IGpio&, emb::IClock& usw.
// (oder ein ganzes emb::Board&) und ist damit auf ESP32, im Test und in der
// Simulation lauffaehig.

#include "emb/Interfaces.h"
#include "emb/Board.h"
