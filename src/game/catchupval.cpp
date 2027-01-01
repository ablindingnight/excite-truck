// AI catch-up. Runs but does nothing, in every mode: nothing outside this file reads its result (gCatchupState).
// It reads catchup.val's Easy, Medium and Hard nodes (begin_t, effect_t, speed_factor, compare_car_pct), blends them
// by AI strength (always 0: Easy's values), and every eighth unpaused tick (TickCatchup) measures player 1's gap to the
// second-place truck (compare_car_pct is 1.0 in all three), when player 1 is behind it, to derive a speed factor.
// The push computer trucks get from far behind is aicar.cpp UpdateAiCarControls' (orbit's rj_plon), not this.
// Talks to: aiskill, deity (positions), phystask, aidriver.
#include <string.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/round.h"
#include "game/moduletag.h"
#include "game/deity.h"
#include "game/raceopts.h"
#include "game/mathutil.h"
#include "game/aiskill.h"
#include "game/catchupval.h"



struct Catchup {
    // begin_t: the gap where the ramp toward speed_factor starts. The ramped factor is never read.
    f32 begin;    // offset 0x0
    // effect_t: the gap span past begin over which the factor ramps from 1 to speed_factor (never read).
    f32 effect;   // offset 0x4
    // Factor the ramp ends at, capped at 1. It feeds only CatchupState::speed_factor, which is never read.
    f32 speed_factor;    // offset 0x8
    // compare_car_pct times the car count; CalculateCatchupValues turns it into gCatchupPlaceFromLast.
    f32 compare;  // offset 0xC
};

struct CatchupState {
    // Gap to the compared car (seconds, 500 a lap), set only when player 0 is behind it; else left stale.
    f32 dist;   // offset 0x0
    // Set when player 0 is behind the compared car by under 1000; chooses the ramp or a factor of 1.
    u8 active;  // offset 0x4
    // 1 to the setting's speed_factor by the gap, 1 when inactive. Nothing reads it, so it changes nothing.
    f32 speed_factor;  // offset 0x8
    // Id of the compared car, stored when player 0 is behind it; never read.
    s32 car;    // offset 0xC
};


s32 gCatchupPlaceFromLast;
s32 gCatchupFrameCounter;  // frame counter
CatchupState gCatchupState;
Catchup gCatchupSettings;

// Reads catchup.val: the nodes Easy, Medium and Hard (ignoring case) fill entries 0 to 2 of tbl with begin_t,
// effect_t, speed_factor and compare_car_pct times n. A missing file is a fatal error.
void LoadCatchupValues(Catchup* tbl, s32 n) {
    Catchup* out;
    ValueTable* table;
    ValueNode* node;
    table = LoadValueTable("catchup.val");
    if (table) {
        for (int i = 0; (node = table->GetChild(i)) != 0; i++) {
            const char* name = node->GetName();
            const char* names[3] = {"Easy", "Medium", "Hard"};
            out = tbl;
            for (u32 j = 0; j < 3; j++, out++) {
                if (!strcasecmp(names[j], name)) {
                    out->begin = node->GetFloat("begin_t");
                    out->effect = node->GetFloat("effect_t");
                    out->speed_factor = node->GetFloat("speed_factor");
                    out->compare = n * node->GetFloat("compare_car_pct");
                }
            }
        }
        FreeValueTable(table);
    } else {
        GamePanic("no catchup.val?");
    }
}

int GetCatchupDistance(f32* dist);

// Finds the car that is gCatchupPlaceFromLast from the back (1 is the last car; the first-place car if there are
// fewer cars). If player 0 is placed behind it, the rank difference to that car becomes the distance, and the catch-
// up is active when that distance is under 1000. The speed factor then goes from 1 to the setting's speed_factor as
// the distance goes from begin to begin + effect (clamped); it is 1 when not active.
void UpdateCatchupValue(void) {
    f32 dist;
    gCatchupState.active = 0;
    int player_car_index = GetPlayerCarIndex(0);
    if (player_car_index >= 0) {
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
        if (found && GetDeityCar(player_car_index)->State()->place > found->place) {
            gCatchupState.dist = CalculateRankDifference(player_car_index, id);
            gCatchupState.car = id;
            gCatchupState.active = gCatchupState.dist < 1000.0f;
        }
    }
    if (GetCatchupDistance(&dist)) {
        f32 t = (dist - gCatchupSettings.begin) /
                ((gCatchupSettings.begin + gCatchupSettings.effect) - gCatchupSettings.begin);
        gCatchupState.speed_factor = LerpClamped(1.0f, gCatchupSettings.speed_factor, t);
    } else {
        gCatchupState.speed_factor = 1.0f;
    }
}

// Loads the three levels and blends their four settings between level lvl and the next by frac, both from the race
// options' AI strength (always 0: lvl 0, frac 0, so the first level's settings). The comparison place counts from
// the back (1 is the last car): compare rounded and raised to at least 1, then capped at n - 1 (the cap wins). The
// speed factor is capped at 1.
void CalculateCatchupValues(s32 n) {
    Catchup tbl[3];
    s32 lvl;
    f32 frac;
    gCatchupState.active = 0;
    LoadCatchupValues(tbl, n);
    ParseAIStrength(&lvl, &frac, GetWorldRaceOpts()->level);
    // The four settings are blended as an array of floats.
    const f32* lo = (const f32*)&tbl[lvl];
    f32 t = frac;
    f32* setting = (f32*)&gCatchupSettings;
    int k = 4;
    while (k--) {
        const f32 value = lo[0] + t * (lo[4] - lo[0]);
        *setting++ = value;
        lo++;
    }
    int cnt = Round(gCatchupSettings.compare);
    cnt = MaxI(cnt, 1);
    gCatchupPlaceFromLast = cnt < n - 1 ? cnt : n - 1;
    gCatchupSettings.speed_factor = MinF(gCatchupSettings.speed_factor, 1.0f);
}

// Sets the speed factor to 1, the frame counter to 0 and the catch-up to not active.
void ResetCatchupState(void) {
    gCatchupState.speed_factor = 1.0f;
    gCatchupFrameCounter = 0;
    gCatchupState.active = 0;
}

// Runs UpdateCatchupValue on every eighth call.
void TickCatchup(void) {
    if ((++gCatchupFrameCounter & 7) == 0) {
        UpdateCatchupValue();
    }
}

// Gives the stored distance and returns whether the catch-up is active.
int GetCatchupDistance(f32* dist) {
    *dist = gCatchupState.dist;
    return gCatchupState.active;
}
