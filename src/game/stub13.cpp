// precip.cpp uses the DropSource constructor for its eight precipitation sources.
// SaveRacingLines in tedash.cpp passes non-null results from GetRacingLine(0) to WriteRacingLine.
// A stripped unit: 2 empty functions and its statics. Called by: tedash.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/dropsource.h"
#include "game/stub13.h"


// Leaves eight static car records zeroed. Rain setup reads up to four droplet sources per car.
DropSource::DropSource(void) {}

// Unused empty editor hook. After a successful file create, the dump would pass line zero up to ten times.
void WriteRacingLine(int, void*) {}
