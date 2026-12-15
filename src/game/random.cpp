// Random numbers (0x80129C24-0x8012A13C): seven independent Marsaglia "RANMAR" generators (the
// 177/169/178/53 seeding and a 97-entry lagged table), with integer and float range helpers.
// Names are guesses.
// Used by physics, AI, effects and menus.
#include "game/common.h"
#include "game/random.h"
#include "game/cmdline.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <math.h>

struct Ranmar {
    u8 ready;    // offset 0x0
    f32 u[97];   // offset 0x4
    f32 c;       // offset 0x188
    f32 cd;      // offset 0x18C
    f32 cm;      // offset 0x190
    s32 i97;     // offset 0x194
    s32 j97;     // offset 0x198
};



Ranmar gRandomGenerators[7];

extern "C" {

void ResetRandomGenerator(int index);
void InitializeRandomGenerator(Ranmar* generator, int ij, int kl);
f32 RanmarNextFloat(Ranmar* generator);

void ResetAllRandomGenerators(void) {
    for (int i = 0; i < 7; i++) {
        ResetRandomGenerator(i);
    }
}

void RandomEnd(void) {}

void ResetRandomGenerator(int index) { InitializeRandomGenerator(&gRandomGenerators[index], 23234, 17371); }

void SeedRandomGenerator(int index, int ij, int kl) {
    if (OptDirectToTrack()) {
        ij = 2721883;
        kl = 1727101;
    } else {
        DebugPrint("seed[%d]: %d, %d", index, ij, kl);
    }
    InitializeRandomGenerator(&gRandomGenerators[index], ij, kl);
}

int RandomInt(int index, int n) {
    int r = n * RanmarNextFloat(&gRandomGenerators[index]);
    return r < n - 1 ? r : n - 1;
}

int RandomIntInRange(int index, int lo, int hi) { return lo + RandomInt(index, hi - lo); }

f32 GetRandomFloatInRange(int index, f32 lo, f32 hi) {
    int r = RandomInt(index, 100000);
    f32 range = hi - lo;
    return lo + range * (r / 99999.0f);
}

// Stripped from ET; only its constant remains.
f32 RandomZero(void) { return 0.0f; }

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
    {
        f32 res = uni - generator->c;
        if (res < 0.0f) {
            res = 1.0f + res;
        }
        return res;
    }
}

}  // extern "C"
