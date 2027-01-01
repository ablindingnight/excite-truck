// Draws the shared parts of each player's race display. The arena draws these first, then adds
// the event's own display. Replay uses the arena's separate replay draw.
// 1. Load raceovr.val for one player or raceovr_2.val for Versus. Request each player's map and
//    gauge art. A race reset clears the lap panel state. Teardown frees the layout, map and art.
// 2. Excite Race and Versus request lap, place, map, heat and the wrong-way and reset warnings.
//    An active Tutorial task drops lap and place. This holds when the AI takes over too.
// 3. Challenge requests heat in all three events. Ring also requests the map and reset warning,
//    and Gate requests the map. Crush requests just heat.
// 4. While a player's view is in crash recovery, the rest of this display is left out. Challenge draws
//    the recovery gauge here; Excite Race and Versus draw their own. The dashboard view can hide heat.
//    The reset prompt shows when the truck is judged stuck, and the wrong-way warning when it heads
//    the wrong way. A requested map goes in its layout box. With no map data, player one gets a
//    progress bar instead.
// Unused: the lap timer panel, damage bars, standings, two record scores and this overlay's camera choice.
// Talks to: overlay, amaster, betarace, zone, ringchal, crushmaster, trackmap, dashhelper, ovlayout.
#include "game/actseq.h"
#include "game/stdoverlay.h"
#include <string.h>
#include <math.h>
#include "game/common.h"
#include "game/racing.h"
#include "game/records.h"
#include "game/ease.h"
#include "game/layoutart.h"
#include "game/options.h"
#include "game/carrival.h"
#include "game/racerslot.h"
#include "game/driver.h"
#include "game/gameloop.h"
#include "game/escape.h"
#include "game/ovlayout.h"
#include "game/idealline.h"
#include "game/world.h"
#include "game/tristrip.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/halfblack.h"
#include "game/worldstate.h"
#include "game/raceinfo.h"
#include "game/gart.h"
#include "game/gamemode.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/raceprog.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/raceopts.h"
#include "game/dashhelper.h"
#include "game/mat3_inl.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"
#include "game/crashmode.h"
#include "game/trackmap.h"

// CarInfo: game/carinfo.h.


class TrackMap;

extern u8 gDriverWarningShown;



extern const f32 kRaceStartLeadTime;

#include "game/gameoverlay.h"
#include "game/mathutil.h"

#include "game/racingoverlay.h"
#include "game/round.h"
#include "game/units.h"

// HUD colours (not referenced by the surviving code).
extern const u32 gHudColors[15] = {
        ARGB(0xDC, 0x00, 0x00, 0x00),
        ARGB(0x90, 0x90, 0x00, 0x00),
        ARGB(0xC8, 0x80, 0x00, 0x00),
        ARGB(0xC8, 0x00, 0x00, 0x60),
        ARGB(0x7F, 0x00, 0x00, 0x00),
        ARGB(0x90, 0x00, 0x00, 0x00),
        ARGB(0xFF, 0xFF, 0xD0, 0x3F),
        ARGB(0xFF, 0xFF, 0xFF, 0xFF),
        ARGB(0x64, 0xFF, 0xFF, 0xFF),
        ARGB(0xA0, 0x00, 0x00, 0x00),
        ARGB(0x82, 0x00, 0x00, 0x00),
        ARGB(0x6E, 0x00, 0x00, 0x00),
        ARGB(0x58, 0x00, 0x00, 0x00),
        ARGB(0x2D, 0x00, 0x00, 0x00),
        ARGB(0x64, 0x00, 0x00, 0x00),
};

RacingOverlay* gRacingOverlays[4];


// Draw "lap / total" from the layout's lap_* elements; the total is left out when showTotal is 0.
void DrawLapCounter(ILayout* layout, int lap, int total, int showTotal) {
    char num[20];
    char den[20];

    DrawTextElemDefault(layout->Find("lap_title"));
    DrawTextElemDefault(layout->Find("lap_fwd_slash"));
    FormatIntWithPrefix(num, sizeof(num), lap);
    DrawLayoutTextF(layout, "lap_numerator", num);
    if (showTotal) {
        FormatIntWithPrefix(den, sizeof(den), total);
        DrawLayoutTextF(layout, "lap_denominator", den);
    }
}

// Slide a 0-1 value up at 1/0.35 per second of world time.
void FadeIn(f32* alpha) {
    if (GetWorldFrameTime() > 0.0f) {
        *alpha = MinF(*alpha + GetWorldFrameTime() / 0.35f, 1.0f);
    }
}

// Slide a 0-1 value down at 1/0.35 per second of world time.
void FadeOut(f32* alpha) {
    if (GetWorldFrameTime() > 0.0f) {
        *alpha = MaxF(*alpha - GetWorldFrameTime() / 0.35f, 0.0f);
    }
}

// Ease the middle of a 0-1 fade; the ends pass through unchanged.
f32 FadeCurve(f32 t) {
    f32 r;
    if (0.0f == t || 1.0f == t) {
        return t;
    }
    r = Ease(t);
    return r;
}

// Stripped from ET; only its strings remain.
TextElem* GetDash(int player, int i) {
    char name[32];
    SafeSprintf(name, sizeof(name), "preferred_dash%d", i);
    return gRacingOverlays[player]->layout->Find(name);
}

// Looks up the lap_body_0 text element in the specified player's racing layout.
TextElem* GetLapBody(int player) {
    return gRacingOverlays[player]->layout->Find("lap_body_0");
}

// The second lap text element: the widescreen layout has its own, otherwise the lap denominator is used.
TextElem* GetLapBody1(int player) {
    if (IsWidescreen()) {
        return gRacingOverlays[player]->layout->Find("lap_body_1_ws");
    } else {
        return gRacingOverlays[player]->layout->Find("lap_denominator");
    }
}

// Draws the player's lap counter with a minimum lap of one and the total number hidden.
void DrawPlayerLapCounter(int player, int lap, int total) {
    DrawLapCounter(gRacingOverlays[player]->layout, MaxI(1, lap), total, 0);
}

// Draws the number in the text element, formatted by FormatIntWithPrefix.
static inline void PrintInt(TextElem* item, s32 value) {
    char buf[20];
    FormatIntWithPrefix(buf, sizeof(buf), value);
    DrawTextElementf(item, buf);
}

// Draws the time in the text element, formatted as a race time.
static inline void PrintTime(TextElem* item, f32 value) {
    char buf[20];
    FormatRaceTime(buf, sizeof(buf), value);
    DrawTextElementf(item, buf);
}

// Unused: the lap panel would slide right as offScreen rises to one. An active race reserves the
// first row for laps remaining or last lap, but both layouts lack those elements. Nonempty labels
// enable the best-lap and third-row fields. Their captions come from the layout. The title is ignored.
void RacingOverlay::DrawTimerBox(f32 offScreen, const char* title, int showLaps, const char* label1,
                                 f32 time1, const char* label2, f32 time2) {
    GartElem box;
    GartElem* p;
    int row;

    p = layout->FindGart("timer_box");
    if (p) {
        box = *p;
    } else {
        GamePanic("RaceOverlay: required layout element \"timer_box\" was not found!");
        box.pos.x = 433.0f;
        box.pos.y = 130.0f;
        box.w = 174.0f;
        box.h = 20.0f;
        box.elemJust = 1;
        box.color = -1;
    }
    offScreen = FadeCurve(offScreen);
    box.pos.x = Lerp(box.pos.x, 50.0f + (box.pos.x + box.w) + GetPlayerViewRightMargin(gRaceInfo->player), offScreen);
    // Reserve the first row whenever the race is active, even if the lap elements are missing
    row = 0;
    if (gRaceInfo->active) {
        if (showLaps) {
            TextElem* it = layout->Find("laps_to_go_title");
            if (it) {
                TextElem item;
                item = *it;
                item.pos.x = box.pos.x;
                item.pos.y = box.pos.y + box.h * row;
                DrawTextElemDefault(&item);
            }
            it = layout->Find("laps_to_go");
            if (it) {
                TextElem item;
                item = *it;
                item.pos.x = box.pos.x + box.w;
                item.pos.y = box.pos.y + box.h * row;
                PrintInt(&item, gRaceInfo->info->laps - gRaceInfo->stats->lap + 1);
            }
        } else {
            TextElem* it = layout->Find("laps_to_go_last_lap");
            if (it) {
                TextElem item;
                item = *it;
                item.pos.x = box.pos.x;
                item.pos.y = box.pos.y + box.h * row;
                DrawTextElemDefault(&item);
            }
        }
        row = 1;
    }
    // Move the second time up a row when the first label is empty or absent
    if (label1 && *label1) {
        TextElem* it = layout->Find("best_lap_title");
        if (it) {
            TextElem item;
            item = *it;
            item.pos.x = box.pos.x;
            item.pos.y = box.pos.y + box.h * row;
            DrawTextElemDefault(&item);
        }
        it = layout->Find("best_lap");
        if (it) {
            TextElem item;
            item = *it;
            item.pos.x = box.pos.x + box.w;
            item.pos.y = box.pos.y + box.h * row;
            PrintTime(&item, time1);
        }
        row++;
    }
    if (label2 && *label2) {
        TextElem* it = layout->Find("timer_box_3_title");
        if (it) {
            TextElem item;
            item = *it;
            item.pos.x = box.pos.x;
            item.pos.y = box.pos.y + box.h * row;
            DrawTextElemDefault(&item);
        }
        it = layout->Find("timer_box_3");
        if (it) {
            TextElem item;
            item = *it;
            item.pos.x = box.pos.x + box.w;
            item.pos.y = box.pos.y + box.h * row;
            PrintTime(&item, time2);
        }
    }
}

// Load the overlay's art, the track map and the layout (one-player or split-screen file), then Reset.
RacingOverlay::RacingOverlay(int player) {
    gRacingOverlays[player] = this;
    useStartCamera = 0;
    raceInfoArt = gArtGet("race_info.art");
    arrowsArt = gArtGet("arrows.art");
    uiArt = gArtGet("uielems.art");
    zoneArt = gArtGet("zonetex3.art");
    zoneTex = LoadTextureByName("zonetex3.tex", 0);
    this->player = player;
    units = 0;
    SyncOptionBool(5, "units", &units);
    map = CreateTrackMap(player);
    if (GetNumPlayers() == 1) {
        layout = LoadOverlayLayout("raceovr.val");
    } else {
        layout = LoadOverlayLayout("raceovr_2.val");
    }
    Reset();
}

enum { kLapPanelIdle, kLapPanelLapInfo, kLapPanelTimedLap };

// Puts the overlay back to its starting state: offScreen 1 (the timer box is off screen), state idle, and unk14,
// unk1C, unk20 and unk28 at their starting values.
void RacingOverlay::Reset(void) {
    unk14 = 6;
    unk1C = -1000.0f;
    unk20 = 0;
    offScreen = 1.0f;
    unk28 = 1.0f;
    state = kLapPanelIdle;
}

// Clears this player's slot in gRacingOverlays and frees the layout, track map, zone texture and the four art sets.
RacingOverlay::~RacingOverlay(void) {
    gRacingOverlays[player] = 0;
    delete layout;
    FreeTrackMap(map);
    map = 0;
    gxForgetTexture(zoneTex);
    zoneTex = -2;
    gArtForget(zoneArt);
    zoneArt = 0;
    gArtForget(uiArt);
    uiArt = 0;
    gArtForget(raceInfoArt);
    raceInfoArt = 0;
    gArtForget(arrowsArt);
    arrowsArt = 0;
}

// Unused: the arena overlay handles the race view and never delegates camera choice here.
// The constructor leaves the start camera off, so this would ask for a chase camera between 0.25 and 10
// seconds of race time or after 99 seconds, and only for computer-driven trucks.
void RacingOverlay::ChooseCamera(void) {
    if (useStartCamera) {
        if (gRaceInfo->time - gRaceInfo->info->start < kRaceStartLeadTime - 0.25f) {
            SetRacingCamera(0x17, -1);
        }
    } else {
        f32 t = gRaceInfo->info->time;
        int show = (t > 0.25f && t < 10.0f) || t > 99.0f;
        int ok = !(gRaceInfo->truck->raceFlags & 0x20);
        int draw = show && ok;
        if (draw) {
            SetRacingCamera(0x17, -1);
        }
    }
}

// Called when the drawn view changes: restart the speed easing from the new truck's speed.
void RacingOverlay::Enter(void) { speed = gRaceInfo->truck->speedXZ; }

// Ease the shown speed toward the truck's speed; the step is larger the further apart they are (5% to 100% a frame).
void RacingOverlay::UpdateSpeed(void) {
    f32 k;
    engine_rpm = gRaceInfo->truck->engine_rpm;
    k = Mph((f32)fabs(speed - gRaceInfo->truck->speedXZ) / 10.0f);
    k = Clamp(k, 0.05f, 1.0f);
    speed = Lerp(speed, gRaceInfo->truck->speedXZ, k);
}

// Pick the panel's title and rows from the race mode and lap stats, then draw it. gRaceInfo->mode is the
// physics mode, and nothing starts mode 1 (kPhysModePlayerDrives), so the mode 1 ("QUALIFY") rows never show.
void RacingOverlay::DrawLapInfo(void) {
    char title[64];
    char label1[64];
    char label2[64];
    f32 time1 = 0.0f;
    f32 time2 = 0.0f;
    int showLaps = 1;

    label1[0] = 0;
    label2[0] = 0;
    if (gRaceInfo->mode != 1) {
        strcpy(title, "Lap  Info");
        if (gRaceInfo->stats->best > 0.1f) {
            strcpy(label1, "Best:");
            time1 = gRaceInfo->stats->best;
        }
    }
    if (gRaceInfo->stats->last > 0.1f &&
        (gRaceInfo->mode != 1 || gRaceInfo->info->laps > 1)) {
        strcpy(label2, "LAST:");
        time2 = gRaceInfo->stats->last;
    }
    if (gRaceInfo->stats->mode == 3) {
        if (gRaceInfo->mode != 1) {
            strcpy(title, "RACE  OVER");
        } else {
            strcpy(title, "LAP  INFO");
            strcpy(label1, "QUALIFY  TIME:");
            time1 = gRaceInfo->stats->best;
        }
    } else if (gRaceInfo->mode == 1) {
        strcpy(title, "QUALIFY");
    } else if (gRaceInfo->stats->lap == gRaceInfo->info->laps ||
               gRaceInfo->info->leaderLap >= gRaceInfo->info->laps) {
        strcpy(title, "LAST  LAP");
        showLaps = 0;
    }
    if (IsTimedLap()) {
        time1 = gRaceInfo->stats->mode == 3 ? gRaceInfo->stats->last
                                                : gRaceInfo->stats->lap_time;
        strcpy(label1, "TIMED  LAP:");
    }
    DrawTimerBox(offScreen, title, showLaps, label1, time1, label2, time2);
}

// Unused: would pass the last lap time for a finished truck or the current lap time otherwise.
// The label enables the first time row but the layout supplies its caption.
void RacingOverlay::DrawTimedLap(void) {
    DrawTimerBox(offScreen, "LAP  INFO", 0, "TIMED  LAP",
                 gRaceInfo->stats->mode == 3 ? gRaceInfo->stats->last
                                                 : gRaceInfo->stats->lap_time,
                 "", 0.0f);
}

// Always 0, so DrawTimedLap and the kLapPanelTimedLap state are never reached.
int RacingOverlay::IsTimedLap(void) { return 0; }



// True in the first 5 s of a lap when the last lap time is over 1, or it is the final lap, or qualifying has begun
// with a lap
// done; also true once past the final lap.
int RacingOverlay::ShowLapInfo(void) {
    RaceInfo* race = gRaceInfo;
    int q = (gRaceInfo->mode == 1 && gRaceInfo->stats->lap > 0);
    return (((gRaceInfo->stats->last > 1.0f || gRaceInfo->stats->lap == gRaceInfo->info->laps) || q) &&
            gRaceInfo->stats->lap_time < 5.0f) ||
           race->stats->lap > race->info->laps;
}

// Run the lap panel's state machine: offScreen goes to 0 to show lap info or the timed lap, and back to 1 when it
// is no longer wanted.
void RacingOverlay::UpdateLapInfo(void) {
    int timed = IsTimedLap();
    int show = ShowLapInfo();
    if (state == kLapPanelIdle) {
        if (timed || show) {
            FadeOut(&offScreen);
            if (timed) {
                DrawTimedLap();
            } else {
                DrawLapInfo();
            }
            if (0.0f == offScreen) {
                state = timed ? kLapPanelTimedLap : kLapPanelLapInfo;
            }
        } else {
            offScreen = 1.0f;
        }
    } else if (state == kLapPanelTimedLap) {
        if (timed) {
            if (offScreen > 0.0f) {
                FadeOut(&offScreen);
            }
            DrawTimedLap();
        } else {
            FadeIn(&offScreen);
            DrawTimedLap();
            if (1.0f == offScreen) {
                state = kLapPanelIdle;
            }
        }
    } else if (show) {
        if (offScreen > 0.0f) {
            FadeOut(&offScreen);
        }
        DrawLapInfo();
    } else {
        FadeIn(&offScreen);
        DrawLapInfo();
        if (1.0f == offScreen) {
            state = kLapPanelIdle;
        }
    }
}

// Per-frame draw. The event picks the parts with gRaceInfo->flags bits: 1 lap counter, 2 place, 8 heat gauge,
// 0x10 damage bar, 0x20 hit bars, 0x40 lap panel, 0x200 wrong way, 0x400 reset, 0x1000 map or progress,
// 0x2000 standings, 0x4000 score. An active crash camera slot returns early, after the boost gauge if this mode
// draws it here. The dashboard view hides the heat gauge, not lap or place.
void RacingOverlay::Draw(void) {
    if (!gRaceInfo->flags) {
        return;
    }
    // Update the viewport. During a crash orbit only the optional boost gauge can be drawn.
    if (gRaceInfo->view != view) {
        Enter();
    }
    view = gRaceInfo->view;
    if (IsCameraRacerSlotActive(gRaceInfo->player)) {
        if (GetGameMode()->ShowsBoostGauge()) {
            DrawBoostGauge(gRaceInfo->player);
        }
        return;
    }
    if (gRaceInfo->player == 0) {
        UpdateDashHelper();
    }
    RaceInfo* ri = gRaceInfo;
    int hidden = ri->view == GetViewCar(ri->player) && ViewShowsDashboard(ri->player);
    GetWorldRaceOpts();
    if (!hidden && (gRaceInfo->flags & 8)) {
        if (!IsEscapeMenuActive()) {
            UpdateSpeed();
        }
        if (gRaceInfo->event->type & 0x80000) {
            DrawHeat();
            DrawOverheatOverlay(gRaceInfo->view);
        }
    }
    // Draw place and lap when requested. The damage and hit bars below have no requesting event.
    if (gRaceInfo->flags & 2) {
        DrawLayoutTextF(layout, "place_numerator", "%d", gRaceInfo->stats->place);
        DrawLayoutTextF(layout, "place_suffix", "%s", GetOrdinalSuffix(gRaceInfo->stats->place));
    }
    if (gRaceInfo->flags & 1) {
        int total = gRaceInfo->info->laps;
        int lap = MaxI(gRaceInfo->stats->lap, 1);
        DrawLapCounter(layout, MinI(lap, total), total, 1);
    }
    if (gRaceInfo->flags & 0x10) {
        CarDrawState* t = gRaceInfo->truck;
        const char* text = "DAMAGE";
        int health = 100.0f * (1.0f - t->damage[0]);
        int shown = 100.0f * (1.0f - t->damage[1]);
        int minHealth = 100.0f * (1.0f - t->damage[2]);
        if (AreRivalsEnabled()) {
            AddDashboardRowC(text, health, shown, minHealth, 7, 1.0f);
        } else {
            AddDashboardRow(text, health, shown, 6, 1.0f);
        }
    }
    if (gRaceInfo->flags & 0x20) {
        CamView* hits = &GetWorld()->views[gRaceInfo->player];
        WorldHitInfo* hit = hits->hits;
        int j;
        for (j = 0; j < 4; j++, hit++) {
            if (hit->id >= 0) {
                if (hit->damage_state > 9 && hit->damage_state < 13) {
                    AddDashboardRow("KILLED", 100.0f * (1.0f - hit->damage), 100.0f * (1.0f - hit->display_damage), 8,
                                    1.0f);
                } else {
                    AddDashboardRow("DAMAGE", 100.0f * (1.0f - hit->damage), 100.0f * (1.0f - hit->display_damage), 8,
                                    1.0f);
                }
            }
        }
    }
    // Check warnings and map after the unused lap panel. The score switch and driver warning stay off.
    // Flag 0x40 is only in NullArenaMaster's one-player flags, and that master is made only when the event type
    // lacks bit 0x200. All four event types have it, so the lap panel never shows.
    if ((gRaceInfo->flags & 0x40) && gRaceInfo->numViews < 3) {
        UpdateLapInfo();
    }
    int warned = 0;
    if ((gRaceInfo->flags & 0x600) && DrawWarnings()) {
        warned = 1;
    }
    if (GetRaceState() == 1 && !warned) {
        DrawTryAgain();
    }
    if ((gRaceInfo->flags & 0x2000) && gRaceInfo->numViews == 1) {
        DrawStandings();
    }
    if ((gRaceInfo->flags & 0x4000) && IsScoreShown()) {
        DrawScore();
    }
    if (gRaceInfo->flags & 0x1000) {
        if (map) {
            GartElem* box = layout->FindGart("track_map");
            if (box) {
                f32 x;
                f32 y;
                LayoutToScreenPos(&x, &y, box->pos.x, box->pos.y, box->elemJust);
                DrawTrackMap(map, x, y, box->w, box->h);
            }
        } else if (gRaceInfo->player == 0) {
            DrawProgress();
        }
    }
    DrawActionText();
}

// Draw "reset" and "wrong_way" text; returns whether wrong-way was shown.
int RacingOverlay::DrawWarnings(void) {
    int wrong;
    if ((gRaceInfo->flags & 0x400) && (gRaceInfo->truck->raceFlags & 0x10)) {
        DrawTextElemDefault(layout->Find("reset"));
    }
    wrong = (gRaceInfo->stats->flags & 4) && (gRaceInfo->flags & 0x200);
    if (wrong) {
        DrawTextElemDefault(layout->Find("wrong_way"));
    }
    return wrong;
}

// Draw an arrow t (0-1) of the way along a bar; index -1 (inactive car) uses the flipped arrow below the bar.
void RacingOverlay::DrawMarker(f32 t, int index, f32 x, f32 y, f32 w, f32 h) {
    int valid = index >= 0;
    f32 aw = GetPictureWidth(arrowsArt, 0);
    f32 ah = GetArtHeight(arrowsArt, 0);
    f32 bottom = y - h;
    f32 px = Lerp(x - aw / 2, x + w - aw / 2, t);
    f32 top = y + ah;
    int flip = !valid;
    DrawSpriteWithSize(arrowsArt, flip, px, valid ? top : bottom, 0.0f, 0.0f);
}

// Fallback to the track map: a thin bar with one marker per human player, at its distance over all laps.
void RacingOverlay::DrawProgress(void) {
    f32 y;
    int n;
    f32 lapLen;
    f32 total;
    int i;

    if (gRaceInfo->numViews == 1) {
        y = 210.0f;
    } else {
        y = GetScreenBottom();
    }
    n = 0;
    QueueColoredRectangle(-165.0f, y, 330.0f, 5.0f, 0xC80000C8);
    lapLen = GetCenterLineLength();
    total = lapLen * GetRaceProgress()->laps;
    for (i = 0; i < GetRealCarSlotCount(); i++) {
        CarDrawState* truck = GetCarInfo(i)->draw;
        f32 t = 0.0f;
        int lap = GetCarInfo(i)->params.lap;
        if (lap > 0) {
            t = (truck->lapDist + (lap - 1) * lapLen) / total;
        }
        DrawMarker(t, GetCarInfo(i)->active ? n++ : -1, -165.0f, y, 330.0f, 5.0f);
    }
}

// Unused: would show nearby places and highlight the player's line. No event requests standings.
void RacingOverlay::DrawStandings(void) {
    int n = GetRealCarSlotCount();
    int place = gRaceInfo->stats->place;
    int before = 2;
    int after = 2;
    int i;
    f32 y;

    if (place <= 2) {
        before = place - 1;
        after += 2 - before;
    } else if (place > n - 2) {
        before += place - (n - 2);
        after = n - place;
    }
    before = MaxI(0, before);
    i = place - before;
    after = MaxI(0, after);
    y = 85.0f;
    for (i = MaxI(1, i); i < gRaceInfo->stats->place; i++) {
        DrawFormattedString(1.0f, -1, 9, -280.0f, y, "%d. %s", i, GetCarInfoByOrder(i - 1)->setup.driverName);
        y -= 20.0f;
    }
    DrawFormattedString(1.0f, -0x100, 9, -280.0f, y, "%d. %s", gRaceInfo->stats->place,
                        gRaceInfo->racer->setup.driverName);
    y -= 20.0f;
    for (i = gRaceInfo->stats->place + 1; i <= gRaceInfo->stats->place + after && i <= GetRealCarSlotCount(); i++) {
        DrawFormattedString(1.0f, -1, 9, -280.0f, y, "%d. %s", i, GetCarInfoByOrder(i - 1)->setup.driverName);
        y -= 20.0f;
    }
}

// Unused: would draw the two record scores in a box at the right of the player's view (uielems.art picture 3).
// The switch for it stays off.
void RacingOverlay::DrawScore(void) {
    u8 a;
    u8 b;
    int score0 = RecordsGetScore(gRaceInfo->view, 0, &a);
    int score1 = RecordsGetScore(gRaceInfo->view, 1, &b);
    f32 x = GetPlayerViewRight(gRaceInfo->player) - 60.0f;
    f32 y = GetPlayerViewTop(gRaceInfo->player) - 314.0f;
    DrawArtPictureRect(uiArt, x, y, 0.0f, 60.0f, 45.0f, 3, -1);
    DrawFormattedString(0.94f, -0x100, 10, x - 10.0f, y, "%d", score0);
    DrawFormattedString(0.94f, -0x100, 10, x - 10.0f, y - 22.5f, "%d", score1);
}



// Draw a textured quad strip as the gauge needle at (x, y), rotated by angle; it pivots 14 units in from its tail.
void RacingOverlay::DrawNeedle(f32 x, f32 y, f32 len, f32 width, f32 angle) {
    ValMatrix frame;
    ValVec3 pts[4];
    int i;

    Mat3FromEuler(&frame.rot, RVec3(0.0f, 0.0f, angle));
    frame.pos.x = x;
    frame.pos.y = y;
    frame.pos.z = 0.0f;
    for (i = 0; i < 4; i++) {
        pts[i].y = (i % 2) ? width / 2 : -width / 2;
        pts[i].x = i < 2 ? len - 14.0f : -14.0f;
        pts[i].z = 0.0f;
        MulVecM(&pts[i], &pts[i], &frame.rot);
        AddVec3(&pts[i], pts[i], frame.pos);
    }
    BeginTexturedDrawWorld(zoneTex);
    BeginTriStrip(4);
    for (i = 0; i < 4; i++) {
        int back = i > 1;
        f32 u = (i % 2) ? 233.0f / 256.0f : 1.0f;
        f32 v = i < 2 ? 156.0f / 256.0f : 1.0f;
        AddStripVertex(pts[i].x, pts[i].y, pts[i].z, u, v, -1, back);
    }
    EndTriStrip();
    EndTexturedDraw();
}

// Sets m from rotations about Y by y, X by x and Z by z, combined by matrix products.
inline void Mat3SetEuler(Mat3* m, f32 x, f32 y, f32 z) {
    Mat3 t;
    Mat3RotY(m, y);
    Mat3RotX(&t, x);
    Mat3Mul(m, &t, m);
    Mat3RotZ(&t, z);
    Mat3Mul(m, &t, m);
}

// Builds a rotation matrix from the vector's X, Y and Z angles for the gauge needle and the TurnEuler helper.
void Mat3FromEuler(Mat3* m, const Vec& r) { Mat3SetEuler(m, r.x, r.y, r.z); }

// Temperature gauge: an arc filled to the truck's heat from 225 to 45 degrees, plus a needle; blinks above 0.66.
void RacingOverlay::DrawHeat(void) {
    f32 heat;
    f32 start = DegToRad(225.0f);
    f32 end = DegToRad(45.0f);
    heat = gRaceInfo->truck->heat;
    int on = (f32)fmod(gRaceInfo->time, 1.0) > 0.5f;
    GartElem* box;
    TextElem* label;

    bool blink = heat > 0.66f && on;
    DrawLayoutArt(layout, "temp_icon", zoneArt, 3);
    box = layout->FindGart("temp_pie");
    if (box) {
        if (blink || gRaceInfo->truck->overheat > 0.0f) {
            DrawOverlayArc(box->pos.x, box->pos.y, box->w, box->h, box->color, Round(80.0f * heat), start,
                        (end - start) / 80.0f, zoneTex, 0.5f, 0.0f, 0.5f + 150.0f / 256.0f, 150.0f / 256.0f);
        } else {
            DrawOverlayArc(box->pos.x, box->pos.y, box->w, box->h, box->color, Round(80.0f * heat), start,
                        (end - start) / 80.0f, zoneTex, 0.0f, 0.0f, 150.0f / 256.0f, 150.0f / 256.0f);
        }
    }
    DrawLayoutArt(layout, "temp_gauge", zoneArt, 0);
    box = layout->FindGart("temp_needle");
    if (box) {
        f32 y;
        f32 x;
        f32 angle = Lerp(start, end, heat);
        LayoutToScreenPos(&x, &y, box->pos.x, box->pos.y, box->elemJust);
        DrawNeedle(x, y, box->w, box->h, angle);
    }
    label = layout->Find("temp_gauge_label");
    if (label) {
        TextElem item;
        item = *label;
        if (blink) {
            item.color = 0x80FFFF00;
        }
        DrawTextElemDefault(&item);
    }
}

// Unused: would blink "Please try again" for half of each second and return 1 when drawn.
// The driver warning switch stays off.
int RacingOverlay::DrawTryAgain(void) {
    int on = (f32)fmod(gRaceInfo->time, 1.0) > 0.5f;
    if (on && gDriverWarningShown) {
        GetPlayerViewCenterX(0);
        WrapAndAddTextRows("Please try again", 12);
        return 1;
    }
    return 0;
}
