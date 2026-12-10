// AI catch-up (0x8013B7B4-0x8013BC90): reads catchup.val per league difficulty (begin_t, effect_t,
// speed_factor, compare_car_pct), blends it by AI strength, and every eighth frame measures the gap
// between the leader and the compared car to scale the AI's speed. Names are guesses apart from the keys.
// Talks to: aiskill, deity (positions), phystask, aidriver.
#include "game/common.h"
#include "game/round.h"
#include "game/moduletag.h"
#include "game/deity.h"
#include "game/raceopts.h"
#include "game/mathutil.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
void ParseAIStrength(s32* lvl, f32* frac, s32 strength);
int GetPlayerCarIndex(int i);
int GetRacerCount(void);
int GetCarIdByPlace(int i);
f32 CalculateRankDifference(int a, int b);
}


extern "C" DeityCar* GetDeityCar(int i);

struct Catchup {
    f32 begin;    // offset 0x0
    f32 effect;   // offset 0x4
    f32 speed;    // offset 0x8
    f32 compare;  // offset 0xC
};

struct CatchupState {
    f32 dist;   // offset 0x0
    u8 active;  // offset 0x4
    f32 speed;  // offset 0x8
    s32 car;    // offset 0xC
};


s32 gCatchupPlaceFromLast;
s32 gCatchupFrameCounter;  // frame counter
CatchupState gCatchupState;
Catchup gCatchupSettings;

extern "C" {

void LoadCatchupValues(Catchup* tbl, s32 n) {
    Catchup* out;
    ValueTable* t;
    ValueNode* c;
    t = LoadValueTable("catchup.val");
    if (t) {
        for (int i = 0; (c = t->GetChild(i)) != 0; i++) {
            const char* name = c->GetName();
            const char* names[3] = {"Easy", "Medium", "Hard"};
            out = tbl;
            for (u32 j = 0; j < 3; j++, out++) {
                if (!strcasecmp(names[j], name)) {
                    out->begin = c->GetFloat("begin_t");
                    out->effect = c->GetFloat("effect_t");
                    out->speed = c->GetFloat("speed_factor");
                    out->compare = n * c->GetFloat("compare_car_pct");
                }
            }
        }
        FreeValueTable(t);
    } else {
        GamePanic("no catchup.val?");
    }
}

int GetCatchupDistance(f32* dist);

void UpdateCatchupValue(void) {
    f32 dist;
    gCatchupState.active = 0;
    int leader = GetPlayerCarIndex(0);
    if (leader >= 0) {
        DState* found;
        int k;
        int i;
        k = gCatchupPlaceFromLast;
        found = 0;
        int id = -1;
        for (i = GetRacerCount() - 1; i >= 0; i--) {
            id = GetCarIdByPlace(i);
            found = GetDeityCar(id)->State();
            if (--k <= 0) {
                break;
            }
        }
        if (found && GetDeityCar(leader)->State()->place > found->place) {
            f32 d = CalculateRankDifference(leader, id);
            gCatchupState.dist = d;
            gCatchupState.car = id;
            gCatchupState.active = gCatchupState.dist < 1000.0f;
        }
    }
    if (GetCatchupDistance(&dist)) {
        f32 t = (dist - gCatchupSettings.begin) / ((gCatchupSettings.begin + gCatchupSettings.effect) - gCatchupSettings.begin);
        gCatchupState.speed = LerpClamped(1.0f, gCatchupSettings.speed, t);
    } else {
        gCatchupState.speed = 1.0f;
    }
}

void CalculateCatchupValues(s32 n) {
    Catchup tbl[3];
    s32 lvl;
    f32 frac;
    gCatchupState.active = 0;
    LoadCatchupValues(tbl, n);
    ParseAIStrength(&lvl, &frac, GetWorldRaceOpts()->level);
    // The four settings are blended as an array of floats: a counted-down loop the compiler unrolls.
    const f32* lo = (const f32*)&tbl[lvl];
    f32 t = frac;
    f32* d = (f32*)&gCatchupSettings;
    int k = 4;
    while (k--) {
        const f32 value = lo[0] + t * (lo[4] - lo[0]);
        *d++ = value;
        lo++;
    }
    int cnt = Round(gCatchupSettings.compare);
    cnt = cnt > 1 ? cnt : 1;
    gCatchupPlaceFromLast = cnt < n - 1 ? cnt : n - 1;
    gCatchupSettings.speed = gCatchupSettings.speed < 1.0f ? gCatchupSettings.speed : 1.0f;
}

void ResetCatchupState(void) {
    gCatchupState.speed = 1.0f;
    gCatchupFrameCounter = 0;
    gCatchupState.active = 0;
}

void TickCatchup(void) {
    if ((++gCatchupFrameCounter & 7) == 0) {
        UpdateCatchupValue();
    }
}

int GetCatchupDistance(f32* dist) {
    *dist = gCatchupState.dist;
    return gCatchupState.active;
}

}  // extern "C"
