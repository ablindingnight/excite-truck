// Supplies seven separate sequences of random choices for computer drivers, effects and loading tips.
// Startup gives all seven the same pair of starting numbers, then restarts one of them from the clock.
// Camera shake and the shuffle of the SD card playlist use that same sequence. Only the playback order changes.
// Each draw advances one sequence.
// Race setup uses the clock and a counter to start three of the seven. A race reset starts those
// three with fresh numbers while recording a replay and reuses the stored numbers otherwise.
// When the lower limit is smaller than the upper, a whole-number choice can reach the lower limit
// but stops one short of the upper limit. To choose a fraction of the way between two limits, divide
// a whole number from 0 through 99,999 by 99,999. This allows either end of the range.
// Unused: launching straight into a track would replace the requested starting numbers with a fixed pair.
// Unused: the shutdown step would follow the title screen loop, which never ends. It would do nothing.
// Talks to: sysinit, app, cmdline, phystask, uidraw, aicar, cammgr, trackmusic.
#include "game/common.h"
#include "game/random.h"
#include "game/cmdline.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <math.h>

struct Ranmar {
    // Set by InitializeRandomGenerator, never read.
    u8 ready;    // offset 0x0
    // RANMAR state: u is the lag table with indexes i97 and j97; c steps down by cd, modulo cm.
    f32 u[97];   // offset 0x4
    f32 c;       // offset 0x188
    f32 cd;      // offset 0x18C
    f32 cm;      // offset 0x190
    s32 i97;     // offset 0x194
    s32 j97;     // offset 0x198
};



Ranmar gRandomGenerators[7];

void InitializeRandomGenerator(Ranmar* generator, int ij, int kl);
f32 RanmarNextFloat(Ranmar* generator);

// Resets all seven random generators with the same seeds, 23234 and 17371.
void ResetAllRandomGenerators(void) {
    for (int i = 0; i < 7; i++) {
        ResetRandomGenerator(i);
    }
}

// Unused shutdown hook for the seven static generators. The shipped front end never returns to cleanup.
void RandomEnd(void) {}

// Seeds generator index with the fixed pair 23234, 17371.
void ResetRandomGenerator(int index) { InitializeRandomGenerator(&gRandomGenerators[index], 23234, 17371); }

// Seeds generator index with ij and kl; with the direct-to-track switch it uses the fixed pair 2721883, 1727101
// instead.
void SeedRandomGenerator(int index, int ij, int kl) {
    if (OptDirectToTrack()) {
        ij = 2721883;
        kl = 1727101;
    } else {
        DebugPrint("seed[%d]: %d, %d", index, ij, kl);
    }
    InitializeRandomGenerator(&gRandomGenerators[index], ij, kl);
}

// A number from 0 to n - 1 from generator index.
int RandomInt(int index, int n) {
    int r = n * RanmarNextFloat(&gRandomGenerators[index]);
    return r < n - 1 ? r : n - 1;
}

// A number from lo up to hi - 1.
int RandomIntInRange(int index, int lo, int hi) { return lo + RandomInt(index, hi - lo); }

// A float from lo to hi in steps of (hi - lo) / 99999 (it uses RandomInt(100000)).
f32 GetRandomFloatInRange(int index, f32 lo, f32 hi) {
    int r = RandomInt(index, 100000);
    f32 range = hi - lo;
    return lo + range * (r / 99999.0f);
}

// Stripped from ET; only its constant remains.
f32 RandomZero(void) { return 0.0f; }

// Build the 97 starting fractions of a RANMAR sequence from two seeds, one bit at a time, with 24 bits
// per fraction. Each draw takes the difference between two entries, then adjusts it by a value that
// steps with every draw. Start the two entries 64 places apart and move both back one place per draw,
// wrapping each from the first entry to the last.
void InitializeRandomGenerator(Ranmar* generator, int ij, int kl) {
    int i = (int)(f32)fmod(ij / 177.0f, 177.0) + 2;
    int j = (int)(f32)fmod((f32)ij, 177.0) + 2;
    int k = (int)(f32)fmod(kl / 169.0f, 178.0) + 1;
    int l = (int)(f32)fmod((f32)kl, 169.0);
    for (int ii = 0; ii <= 96; ii++) {
        f32 s = 0.0f;
        f32 t = 0.5f;
        int jj = 0;
        do {
            int m = (f32)fmod((f32)fmod((f32)(i * j), 179.0) * k, 179.0);
            i = j;
            j = k;
            k = m;
            l = (f32)fmod(53.0f * l + 1.0f, 169.0);
            if ((f32)fmod((f32)(l * m), 64.0) >= 32.0f) {
                s += t;
            }
            t = 0.5f * t;
            jj++;
        } while (jj <= 23);
        generator->u[ii] = s;
    }
    generator->c = 362436.0f / 16777216.0f;
    generator->cd = 7654321.0f / 16777216.0f;
    generator->cm = 16777213.0f / 16777216.0f;
    generator->i97 = 96;
    generator->j97 = 32;
    generator->ready = 1;
}

// Steps the generator once and returns a float from 0 to 1.
f32 RanmarNextFloat(Ranmar* generator) {
    f32 uni = generator->u[generator->i97] - generator->u[generator->j97];
    if (uni < 0.0f) {
        uni = 1.0f + uni;
    }
    generator->u[generator->i97] = uni;
    if (--generator->i97 < 0) {
        generator->i97 = 96;
    }
    if (--generator->j97 < 0) {
        generator->j97 = 96;
    }
    generator->c -= generator->cd;
    if (generator->c < 0.0f) {
        generator->c += generator->cm;
    }
    f32 res = uni - generator->c;
    if (res < 0.0f) {
        res = 1.0f + res;
    }
    return res;
}
