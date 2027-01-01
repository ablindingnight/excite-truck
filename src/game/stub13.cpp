// Two empty steps for rain splashes and the track editor.
// Runs but does nothing: startup leaves eight records for rain splashes on trucks at zero.
// Unused: the editor cannot create its output file. The racing line writer would write nothing.
// Talks to: precip, tedash.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/dropsource.h"
#include "game/stub13.h"


// Runs but does nothing: this empty step leaves all eight truck splash records at zero during startup.
// Later, rain setup can read up to four splash areas per truck. The two truck files with splash areas give three each.
DropSource::DropSource(void) {}

// Unused: the editor cannot create its track file. If it could, the editor would send the first racing line
// to this empty writer up to ten times, stopping if the line was missing.
void WriteRacingLine(int, void*) {}
