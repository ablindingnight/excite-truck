// Ring challenge, Freestyle in the code: amaster's GameMode for event type "freestyle" (kEventFreestyle,
// freestyle.val). Players meet it only in Challenge ("Ring Challenge", path "Ring"): career_finland_freestyle (time
// limit 120 s) and career_fiji_freestyle (130 s), one truck, Normal or Super (difficulty 0 or 1). A run: 6 sets, each
// one ring (3 sizes at one spot) with arrows and a map marker. A hit (the truck's centre within radius + 1 m of the
// ring's centre) scores stars: radius 12 m = 5, 9 m = 10, 6 m = 15; the next ring is one size smaller. Going past the
// ring's plane without a hit is a miss: 0 stars, next ring one size larger (both capped). Normal starts at the 5-star
// ring, Super at the 15. The clock counts down from the green flag; the run ends after set 6 or at 0 ("OUT OF TIME!").
// Score = stars + whole seconds left, graded by the event's grades; S passes: 105 Normal, 130 Super. At most 75 or 90
// stars, so S needs 30 or 40 s left. 2.25 s later the results show stars, the time bonus counting up (a button in its
// first second jumps to the end), grade, a continue wait, final score. Standings: place 1. Laps: 999, no lap finish.
// As in Excite, an undamaged truck can get a Reset prompt from 5 s after placement for sustained wrong-way driving
// or over 6 s of poor off-road progress. Fiji sets 5 and 6 check respawn circles in order, starting with the second.
// Entry activates a circle without moving the truck. Leaving the last ends the chain. Otherwise leaving the active
// circle or facing against it counts as stuck. Rings vanish and cannot score. After over 2 s stuck, a prompt offers
// Reset to the next point or the last again, 25 ft up at 60 mph. Unused: Tutorial has no Ring task. Hard has
// no menu choice or ring data. Talks to: ring, gradesched, deity.
#include "game/xlobj.h"
#include "game/ring.h"
#include "game/amaster.h"
#include "game/mem.h"
#include "game/physics.h"
#include "game/v2.h"
#include <string.h>

#include <stddef.h>
#include <math.h>
#include "game/common.h"
#include "game/ringchal.h"
#include "game/placecar.h"
#include "game/ovlayout.h"
#include "game/carbody.h"
#include "game/replay.h"
#include "game/modeinl.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/grades.h"
#include "game/gradesched.h"
#include "game/difficulty.h"
#include "game/phystask.h"
#include "game/ident.h"
#include "game/stdoverlay.h"
#include "game/world.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/lerpv2.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/pathset.h"
#include "game/valuebinding.h"
#include "game/gart.h"
#include "game/idealline.h"
#include "game/centerline.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/ilayout.h"

#include "game/simplearray.h"
#include "game/locstring.h"
#include "game/raceprog.h"
#include "game/respawn.h"
#include <revolution/MTX/vec.h>
#include "game/springcar.h"
#include "game/idriver.h"
#include "game/sound.h"
#include "game/clamp01.h"
#include "game/haschild.h"
#include "game/ease.h"
#include "game/stopsound.h"
#include "game/strcopy.h"
#include "game/dashhelper.h"
#include "game/deity.h"
#include "game/v2ops.h"

// Art animation player (artanim.cpp).
struct ArtXform;  // artanim.cpp
#include "game/artplayer.h"
#include "game/resultscreen.h"
#include "game/textelem.h"
#include "game/layoutart.h"
#include "game/trackmap.h"



// Respawn, CarPlace: game/respawn.h.


#include "game/nearzero.h"
#define NearZeroF(x) (FAbs(x) <= FLT_EPSILON)

struct IdealLineRes;


static inline f32 Time(void);



#include "game/configroot.h"
#include "game/vec3_inl.h"
#include "game/collvol.h"

struct ObjInfo {
    // Starts unloaded with model -1, no shadow or value node, and type 3.
    ObjInfo(void) {
        loaded = 0;
        model = -1;
        obj = 0;
        xlo = 0;
        type = 3;
    }
    // A loaded entry unloads its model unless the handle is -1, then
    // clears the shadow and value node pointers.
    ~ObjInfo(void) {
        if (loaded) {
            loaded = 0;
            if (model != -1) {
                mrModelUnload(model);
                model = -1;
            }
            obj = 0;
            xlo = 0;
        }
    }
    // The dyno's "model", for type 1 only; -1 otherwise.
    s32 model;      // offset 0x0
    // Type 0 only: the shadow entry CreateShadows makes from xlo.
    Shadow* obj;      // offset 0x4
    // The dyno's "xlo_info" node.
    ValueNode* xlo;  // offset 0x8
    // 0 has xlo_info, 1 draws model, 3 until loaded; 2 (teleport) is never set here.
    s32 type;       // offset 0xC
    u8 loaded;      // offset 0x10
    u8 pad11[3];
    // The "object" node's "unfloat_frame64".
    ValMatrix mtx;  // offset 0x14
};

#include "game/objteleport.h"

namespace {
struct ObjSet {
    // Clears loaded, infos, teles and teleport_index (leaving active and time uninitialized).
    ObjSet(void) {
        loaded = 0;
        infos = 0;
        teles = 0;
        teleport_index = 0;
    }
    // When loaded, clears the flag and deletes and nulls the infos and
    // teles arrays.
    ~ObjSet(void) {
        if (loaded) {
            loaded = 0;
            delete infos;
            infos = 0;
            delete teles;
            teles = 0;
        }
    }
    u8 Load(ValueNode* set, ValueTable** dynos);
    void CreateShadows(void);
    void CheckTeleport(CollVolume* car);
    // The current teleport.
    ObjTeleport* Current(void) const { return &teles->data[teleport_index]; }
    // Returns the following teleport if one exists, otherwise the current one. Leaves the index unchanged.
    ObjTeleport* Next(void) const {
        int i = teleport_index;
        if (i + 1 < teles->count) {
            return &teles->data[i + 1];
        }
        return &teles->data[i];
    }
    DynamicSimpleArray<ObjInfo>* infos;      // offset 0x0
    DynamicSimpleArray<ObjTeleport>* teles;  // offset 0x4
    void Reset(void);
    // Arena::Deactivate switches off each object present in the set.
    void DisableObjects(void) {
        for (int j = 0; j < infos->count; j++) {
            Shadow* h = infos->data[j].obj;
            if (h) {
                SetXLItemOn(h, 0);
            }
        }
    }
    u8 loaded;                   // offset 0x8
    // Set by ActivateObjSet; once cleared, the set's models fade out over 0.25 s.
    u8 active;                   // offset 0x9
    u8 padA[2];
    // gPhysicsTime when it was last activated or deactivated; -100 after Reset.
    f32 time;                    // offset 0xC
    // Index in teles (the set's teleport nodes, in order) of the current one.
    s32 teleport_index;  // offset 0x10
};

struct SetStat {
    // Set when the set closed with a ring hit; only then do its points count.
    u8 done;      // offset 0x0
    // The set's points (stars: 5, 10 or 15), -1 until the set comes up; not a best.
    s32 best;     // offset 0x4
    // Time() when the set closed, -100 before.
    f32 time;     // offset 0x8
    // The seconds left while the set was live; never read.
    f32 score;    // offset 0xC
};

struct ArenaTimer {
    void Set(f32 t);
    void Reset(void);
    f32 Get(void);
    void Draw(class ILayout* layout) const;
    // Tests for zero or negative time before this step can subtract another frame from the countdown.
    int Expired(void) { return t <= 0.0f; }
    // Seconds left; Tally counts it down after the green flag.
    f32 t;      // offset 0x0
    // The event's "time_limit", else 120 seconds.
    f32 limit;  // offset 0x4
};

}  // namespace

// A value table this unit owns and releases (FreeValueTable) when it goes; not tableref.h's TableRef.
struct OwnedTable {
    // Releases the arena's obstacle definition table when the owning member is destroyed.
    ~OwnedTable(void) { FreeValueTable(t); }
    ValueTable* t;
};

// Every arena is a preloader (preload.cpp): it counts and spawns its dynos.
#include "game/preload.h"

namespace {
struct PlayerData;
class Arena : public Preloader {
public:
    Arena(void);
    virtual s32 Size(void);        // 0x8: counts the arena's dynos
    virtual void Load(void);       // 0xC: spawns them
    virtual ~Arena(void);          // 0x10
    void Init(void);
    void Setup(void);
    int CountFiles(ValueNode* cfg);
    int CountRingSets(void);
    void Step(PlayerData* player);
    void Tally(void);
    int PointValue(void);
    void SetName(char* buf, int n);
    void ShowSetGems(void);
    void ActivateRingSet(void);
    void ActivateObjSet(void);
    void ClearGems(void);
    void Reset(void);
    void Deactivate(int i);
    void DrawModels(void);
    ArenaTimer timer;              // offset 0x8
    // Never set or read.
    s32 f10;                       // offset 0x10
    // race.res/obstacle.val, where the object files' dynos are looked up.
    OwnedTable dynos;                // offset 0x14
    // One per child of each "object_file_<n>" table of the event.
    DynamicSimpleArray<ObjSet>* sets;          // offset 0x18
    DynamicSimpleArray<SetStat>* stats;        // offset 0x1C
    // mapgems.art, for the track map marker.
    gArtSet* art;                     // offset 0x20
    // The track map marker of the current ring set, -1 when none.
    s32 map_marker;                       // offset 0x24
    // Runs 0 to 1.75 s and wraps; the current set's star pulses over its first 0.75 s.
    f32 star_pulse_time;                       // offset 0x28
    // Indexes sets and stats, and names the ring sets (set_<curSet>_5 and so on).
    s32 curSet;                    // offset 0x2C
    s32 total_score;                       // offset 0x30
    // The total shown, which Tally counts up to total_score.
    s32 display_score;                       // offset 0x34
    s32 nSets;                     // offset 0x38
    // The number of object sets (it counts files only while Setup loads them).
    s32 nFiles;                    // offset 0x3C
    // GetDifficultyLevel(); when not 0, Reset starts at difficulty 2.
    s32 initial_difficulty;                       // offset 0x40
    // The ring level 0 to 2 (radius 12, 9, 6 m), not the game's difficulty (that is initial_difficulty): picks the
    // set_<n>_5, _10 or _15 rings; up on a hit, down on a miss.
    s32 difficulty;                // offset 0x44
    // Set when the last set closes; a time-out sets only done.
    u8 complete;                        // offset 0x48
    // Set when the last set closes or the time runs out.
    u8 done;                        // offset 0x49
    // Cleared when a set closes, until none of the next set's rings counts as passed.
    u8 ringSetActive;              // offset 0x4A
    u8 pad4B;
    // ringhit, cheerhit, longcheer (10 or 15 points), rctally, missflag, levelup and rcfail .sfx.
    GameSound* sRingHit;              // offset 0x4C
    GameSound* sCheerHit;             // offset 0x50
    GameSound* sLongCheer;            // offset 0x54
    GameSound* sTally;                // offset 0x58
    GameSound* sMissFlag;             // offset 0x5C
    GameSound* sLevelUp;              // offset 0x60
    GameSound* sFail;                 // offset 0x64
};

struct PlayerData {
    PlayerData(int i);
    // Reads the current profile slot during player data teardown and discards the result.
    ~PlayerData(void) { IdentGetCurrentSlot(); }
    // Zeros the player's score and clears the stuck flag and timer.
    void Reset(void) {
        score = 0;
        ClearStuck();
    }
    // The stuck flag and its timer always change together.
    void SetStuck(void) {
        stuck = 1;
        stuck_time = 0.0f;
    }
    // Clears the player's stuck flag and resets the accumulated stuck time to zero.
    void ClearStuck(void) {
        stuck = 0;
        stuck_time = 0.0f;
    }
    int Stuck(void);
    struct CarBody* Car(void);
    // The shown total (arena.display_score), which the results report.
    s32 score;  // offset 0x0
    s32 index;  // offset 0x4
    u8 stuck;      // offset 0x8
    u8 pad9[3];
    // Seconds stuck; past 2, TeleCheck reports the car stuck (the Reset prompt; Help then respawns it).
    f32 stuck_time;     // offset 0xC
};

class RingResults : public ChallengeResults {
public:
    void Open(void);
    RingResults(void);
    // Releases any results layout and sounds that remain after the ring challenge overlays close.
    ~RingResults(void) { Unload(); }
    void Update(int score, int rings, int bonus);
    // Names the finish animation's ring_score text field, which shows the ring points before the time bonus.
    static const char* ScoreKey(void) { return "ring_score"; }
    // Supplies the animation filename used to build the ring challenge finish screen.
    static const char* FinishFile(void) { return "a_ring_finish.val"; }
    void Load(void);
};

}  // namespace

#include "game/raceresultentry.h"
#include "game/readbound.h"
#include "game/racesetup.h"
#include "game/artelem.h"

namespace {
class RingChalMaster : public GameMode {
public:
    RingChalMaster(const RaceSetup* race);
    virtual ~RingChalMaster(void);
    virtual void Reset(void);
    virtual int IsCarActive(int car) const;
    virtual int DrawIntro(int view);
    virtual f32 GetIntroTime(void);
    virtual void FillResults(RaceStandings* out_results);
    virtual void LoadOverlays(void);
    virtual void UnloadOverlays(void);
    virtual void DrawOverlay(int p) const;
    virtual void DrawReplayOverlay(int view);
    virtual void DrawModels(void);
    virtual void DrawEffects(void);
    virtual int GetOverlayFlags(int p);
    virtual int GetStartPosition(struct Respawn* out, int idx, int c);
    virtual void Update(void);
    virtual int IsDone(void) const;
    virtual int CanContinue(void) const;
    virtual int HasClosure(void);
    virtual int DrawClosure(int view) const;
    virtual int HandleKey(int p, int key);
    virtual int IsPlayerDriving(int car);
    virtual void RespawnCarNearPlace(int car, int b);
    virtual int GetRespawn(int car, struct Respawn* r, int c);
    virtual int CheckCarStuck(int car, u8* out);
    void PadStuck(int car, CarBody* race_car);
    void DrawRings(void) const;
    FixedSimpleArray<PlayerData*, 8> players;  // offset 0x4
    Arena arena;              // offset 0x30
    // The freestyle.val overlay, loaded by LoadOverlays.
    ILayout* layout;          // offset 0x98
    // 1 until the arena's end has been recorded; IsCarActive returns it.
    u8 active;                   // offset 0x9C
    u8 pad9D[3];
    // gPhysicsTime when the arena was first seen done, -100 before.
    f32 finish_time;                  // offset 0xA0
    // chal_prerace.sfx: 6.75 s before the green flag, with one player and no tutorial or replay.
    GameSound* sPreRace;         // offset 0xA4
    u8 prerace_sound_started;                   // offset 0xA8
    u8 padA9[3];
    RingResults results;   // offset 0xAC
};

}  // namespace


// With a layout: writes the ring count; with a bonus and a start time the counted amount n grows from 0 to the bonus
// over 1 s, timeBonus showing n and timeLeft the rest as a time (with noBonus, timeLeft and bonusTitle are blank;
// timeBonus is still written); then updates the score.
void RingResults::Update(int score, int rings, int bonus) {
    if (layout) {
        FormatIntegerBuffer(countText, 0x14, rings);
        int shown = bonus;
        int n = 0;
        if (bonus && start > 0.0f) {
            f32 now = gPhysicsTime;
            n = LerpRange(0.0f, 1.0f, 0.0f, 0.5f + bonus, now - start);
            shown = bonus - n;
        }
        SafeSprintf(timeBonus, 0x14, "%d", n);
        static LocString s("ResultsOverlay:TIME_BONUS_CAPS");
        if (noBonus) {
            SafeStrCopy(timeLeft, "", 0x14);
            SafeStrCopy(bonusTitle, "", 0x14);
        } else {
            FormatTime(timeLeft, 0x14, 2, shown);
            SafeStrCopy(bonusTitle, s.Get(), 0x14);
        }
        UpdateScore(score, bonus);
    }
}

RingChalMaster* gRingChalMaster;

// Loads the dyno table "race.res/obstacle.val" and the art "mapgems.art", makes the seven sounds (ringhit.sfx through
// rcfail.sfx) as dash sounds at volume 1, sets map_marker to -1 and ringSetActive to 1, clears complete, done,
// star_pulse_time, nSets and nFiles, and stores GetDifficultyLevel() in initial_difficulty.
inline Arena::Arena(void) {
    dynos.t = LoadValueTable("race.res/obstacle.val");
    art = gArtGet("mapgems.art");
    sRingHit = CreateSoundDash("ringhit.sfx", kSndClassCountdown, 0, 0);
    sCheerHit = CreateSoundDash("cheerhit.sfx", kSndClassCountdown, 0, 0);
    sTally = CreateSoundDash("rctally.sfx", kSndClassCountdown, 0, 0);
    sLongCheer = CreateSoundDash("longcheer.sfx", kSndClassCountdown, 0, 0);
    sMissFlag = CreateSoundDash("missflag.sfx", kSndClassCountdown, 0, 0);
    sLevelUp = CreateSoundDash("levelup.sfx", kSndClassCountdown, 0, 0);
    sFail = CreateSoundDash("rcfail.sfx", kSndClassCountdown, 0, 0);
    map_marker = -1;
    complete = 0;
    done = 0;
    ringSetActive = 1;
    star_pulse_time = 0.0f;
    nSets = 0;
    nFiles = 0;
    if (sRingHit) {
        sRingHit->SetVolume(1.0f);
    }
    if (sCheerHit) {
        sCheerHit->SetVolume(1.0f);
    }
    if (sTally) {
        sTally->SetVolume(1.0f);
    }
    if (sLongCheer) {
        sLongCheer->SetVolume(1.0f);
    }
    if (sMissFlag) {
        sMissFlag->SetVolume(1.0f);
    }
    if (sLevelUp) {
        sLevelUp->SetVolume(1.0f);
    }
    if (sFail) {
        sFail->SetVolume(1.0f);
    }
    initial_difficulty = GetDifficultyLevel();
}

// Starts with no layout and no sounds, and fills each text buffer, countText through outOfTimeText, with "000".
inline RingResults::RingResults(void) {
    InitChallengeResults(this);
}

// Stores the car index, calls IdentGetCurrentSlot without keeping the result and clears the stuck timer.
inline PlayerData::PlayerData(int i) {
    index = i;
    IdentGetCurrentSlot();
    stuck_time = 0.0f;
}

// Releases the map gem art and deletes the seven sounds that were made, the object sets and the set stats (the dyno
// table goes with dynos' own destructor).
inline Arena::~Arena(void) {
    gArtForget(art);
    if (sRingHit) {
        delete sRingHit;
    }
    if (sLongCheer) {
        delete sLongCheer;
    }
    if (sTally) {
        delete sTally;
    }
    if (sCheerHit) {
        delete sCheerHit;
    }
    if (sMissFlag) {
        delete sMissFlag;
    }
    if (sLevelUp) {
        delete sLevelUp;
    }
    if (sFail) {
        delete sFail;
    }
    delete sets;
    delete stats;
}

// Counts the set's "object" children that are not teleports.
static inline int CountInfos(ValueNode* set) {
    ValueNode* node;
    int n = 0;
    int i;
    for (i = 0; (node = set->GetChildAt(i)) != 0; i++) {
        if (!strcasecmp(node->GetName(), "object") && strcasecmp(node->GetValue("dyno"), "teleport")) {
            n++;
        }
    }
    return n;
}

// Counts the set's "object" children that are teleports.
static inline int CountTeles(ValueNode* set) {
    ValueNode* node;
    int n = 0;
    int i;
    for (i = 0; (node = set->GetChildAt(i)) != 0; i++) {
        if (!strcasecmp(node->GetName(), "object") && !strcasecmp(node->GetValue("dyno"), "teleport")) {
            n++;
        }
    }
    return n;
}

// Takes an object set node and the dyno table: sizes infos and teles by the set's "object" children, then for each
// non-teleport object finds its "dyno" by "name" in the table (unknown is fatal) and keeps its xlo_info (type 0) or
// loads its "model" (type 1); teleports keep "radius" (default 80). All keep "unfloat_frame64". Sets loaded; returns 1.
inline u8 ObjSet::Load(ValueNode* set, ValueTable** dynos) {
    ValueNode* node;
    infos = new ("ObjectInfo") DynamicSimpleArray<ObjInfo>(CountInfos(set), "rc_object_info");
    teles = new ("ObjectTeleport") DynamicSimpleArray<ObjTeleport>(CountTeles(set), "rc_object_teleport");
    u8 ok = 1;
    for (int i = 0; (node = set->GetChildAt(i)) != 0; i++) {
        if (strcmp(node->GetName(), "object")) {
            continue;
        }
        if (strcmp(node->GetValue("dyno"), "teleport")) {
            ObjInfo* o = infos->Add();
            const char* dyno = node->GetValue("dyno");
            int j;
            ValueNode* d;
            for (j = 0; (d = (*dynos)->GetChild(j)) != 0; j++) {
                if (!strcmp(d->GetName(), "dyno") && !strcmp(d->GetValue("name"), dyno)) {
                    break;
                }
            }
            if (!d) {
                GamePanic("freestyle: unknown dyno type %s", dyno);
            }
            if (HasChild(d, "xlo_info")) {
                o->type = 0;
                o->xlo = d->FindChild("xlo_info");
            } else if (!strcmp(dyno, "teleport")) {
                o->type = 2;
            } else {
                o->type = 1;
                o->model = mrModelLoad(d->GetValue("model"), 0, 0);
            }
            o->mtx = node->GetMatrix("unfloat_frame64");
            o->loaded = 1;
            if (!o->loaded) {
                ok = 0;
            }
        } else if (!strcmp(node->GetValue("dyno"), "teleport")) {
            ObjTeleport* t = teles->Add();
            if (strcmp(node->GetValue("dyno"), "teleport")) {
                GamePanic("Trying to load non-teleport object as teleport");
            }
            t->mtx = node->GetMatrix("unfloat_frame64");
            t->radius = node->GetFloat("radius", 80.0f);
            t->valid = 1;
            if (!t->valid) {
                ok = 0;
            }
        }
    }
    loaded = ok;
    return ok;
}

// Counts the keys object_file_0, object_file_1, ... that the config has, in a row.
inline int Arena::CountFiles(ValueNode* cfg) {
    char name[0x1E];
    int n = 0;
    SafeSprintf(name, 0x1E, "object_file_0");
    while (cfg->Has(name)) {
        n++;
        SafeSprintf(name, 0x1E, "object_file_%i", n);
    }
    return n;
}

// Counts the ring sets in the event's ring file (the config key named by the "ring_file_key" tuning string): n goes
// up while the file has a "ring_set" whose "name" contains "set_<n>_". 0 when the key or the file is missing.
inline int Arena::CountRingSets(void) {
    ValueNode* cfg = GetRaceEventInfo()->node;
    const char* key = GetDifficultyTuningString("ring_file_key");
    int found;
    int n = 0;
    if (cfg->Has(key)) {
        ValueTable* table = TryLoadValueTable(cfg->GetValue(key));
        if (table) {
            do {
                char prefix[0x1E];
                int i;
                found = 0;
                SafeSprintf(prefix, 0x1E, "set_%i_", n);
                for (i = 0; table->GetChild(i) != 0; i++) {
                    if (!strcmp(table->GetChild(i)->GetName(), "ring_set") &&
                        strstr(table->GetChild(i)->GetValue("name"), prefix)) {
                        found = 1;
                        n++;
                        break;
                    }
                }
            } while (found);
            FreeValueTable(table);
        }
    }
    return n;
}

// Saves the event's time_limit in seconds, or 120 if absent, for the next reset of the countdown.
inline void ArenaTimer::Set(f32 t) { limit = t; }

// Reads the time limit, loads every object file, counts the ring sets and builds the per-set stats.
inline void Arena::Setup(void) {
    char name[0x1E];
    ValueNode* cfg = GetRaceEventInfo()->node;
    if (cfg->Has("time_limit")) {
        timer.Set(cfg->GetFloat("time_limit"));
    } else {
        timer.Set(120.0f);
    }
    SafeSprintf(name, 0x1E, "object_file_0");
    sets = new ("rc_object_sets") DynamicSimpleArray<ObjSet>(CountFiles(cfg), "rc_object_files");
    while (cfg->Has(name)) {
        ValueTable* table = TryLoadValueTable(cfg->GetValue(name));
        if (table) {
            ValueNode* node;
            for (int i = 0; (node = table->GetChild(i)) != 0; i++) {
                sets->Add()->Load(node, &dynos.t);
            }
            FreeValueTable(table);
        } else {
            DebugPrint("FreestyleArenaMaster: can't load object file '%s'. Object load ceased.", name);
            return;
        }
        SafeSprintf(name, 0x1E, "object_file_%d", ++nFiles);
    }
    nFiles = sets->Count();
    nSets = CountRingSets();
    stats = new ("rc_ringsetstats") DynamicSimpleArray<SetStat>(nSets, "rc_ringsetstats");
    for (int i = 0; i < nSets; i++) {
        SetStat st;
        st.done = 0;
        st.best = -1;
        st.time = -100.0f;
        st.score = -100.0f;
        stats->Push(st);
    }
}

// Sets the time limit and loads object files, then gives the ring variants of each set number one shared record.
inline void Arena::Init(void) { Setup(); }

// Makes a record for each car of the race, sets up the rings and the arena, and loads the pre-race sound
// (chal_prerace.sfx).
inline RingChalMaster::RingChalMaster(const RaceSetup* race) {
    int i;
    gRingChalMaster = this;
    players.Clear();
    for (i = 0; i < race->cars.count; i++) {
        PlayerData* p = new ("playerdata") PlayerData(i);
        players.Push(p);
    }
    InitRings();
    arena.Init();
    layout = 0;
    active = 1;
    finish_time = -100.0f;
    sPreRace = CreateSound2D("chal_prerace.sfx", kSndClassCountdown);
    prerace_sound_started = 0;
}

// Creates the freestyle event's ring challenge master with one player record per car.
GameMode* CreateRingChalMaster(const RaceSetup* race) { return new ("ringchalmaster") RingChalMaster(race); }

// Counts the set's objects of type 0.
static inline int CountDynos(const ObjSet& set) {
    int c = 0;
    for (int j = 0; j < set.infos->count; j++) {
        if (set.infos->data[j].type == 0) {
            c++;
        }
    }
    return c;
}

// The number of type 0 objects in all the sets.
inline s32 Arena::Size(void) {
    int n = 0;
    for (int i = 0; i < sets->Count(); i++) {
        n += CountDynos(*sets->At(i));
    }
    return n;
}


// Makes a shadow entry for each of the set's type 0 objects.
inline void ObjSet::CreateShadows(void) {
    for (int j = 0; j < infos->count; j++) {
        ObjInfo* o = infos->At(j);
        if (o->type == 0) {
            o->obj = CreateShadowEntry(o->xlo, &o->mtx);
        }
    }
}

// Makes the shadows of every set.
inline void Arena::Load(void) {
    for (int i = 0; i < sets->count; i++) {
        sets->At(i)->CreateShadows();
    }
}

// Writes the ring set name for the current set and difficulty: set_<n>_5, set_<n>_10 or set_<n>_15 for difficulty 0,
// 1 or 2 (any other is fatal).
inline void Arena::SetName(char* buf, int n) {
    switch (difficulty) {
    case 0:
        SafeSprintf(buf, n, "set_%i_5", curSet);
        break;
    case 1:
        SafeSprintf(buf, n, "set_%i_10", curSet);
        break;
    case 2:
        SafeSprintf(buf, n, "set_%i_15", curSet);
        break;
    default:
        GamePanic("Unknown difficulty specification in Ring Challenge mode");
        break;
    }
}


// Shows every object of a set.
static inline void ShowSetObjs(ObjSet* object_set) {
    int i;
    for (i = 0; i < object_set->infos->count; i++) {
        if (object_set->infos->data[i].obj) {
            SetXLItemOn(object_set->infos->data[i].obj, 1);
        }
    }
}

// The current arena set.
static inline ObjSet* CurrentSet(Arena* arena) {
    return &arena->sets->data[arena->curSet];
}

// Resets the track map marker, if there is one.
inline void Arena::ClearGems(void) {
    if (map_marker != -1) {
        ResetTrackMapMarker(map_marker);
        map_marker = -1;
    }
}

// When the current set exists, marks it active at the current time, clears its teleport index and shows its objects.
inline void Arena::ActivateObjSet(void) {
    if (curSet < nFiles) {
        ObjSet* s = sets->At(curSet);
        s->active = 1;
        s->time = gPhysicsTime;
        s->teleport_index = 0;
        ShowSetObjs(s);
    }
}

// Enables the ring set of the current set's name.
inline void Arena::ActivateRingSet(void) {
    char name[0x1E];
    SetName(name, 0x1E);
    ActivateRingSetByName(name);
}

// Moves the track map marker to the current ring set: drops any old marker, then adds part 2 of mapgems.art at the x
// and z of the set's ring of radius 12, 9 or 6 for difficulty 0, 1 or 2 (any other difficulty is fatal).
inline void Arena::ShowSetGems(void) {
    char name[0x1E];
    if (map_marker != -1) {
        ClearGems();
    }
    SetName(name, 0x1E);
    switch (difficulty) {
    case 0: {
        V2 g = FindRingPosition(name, 12);
        map_marker = AddTrackMapIcon(&g, art, 2);
        break;
    }
    case 1: {
        V2 g = FindRingPosition(name, 9);
        map_marker = AddTrackMapIcon(&g, art, 2);
        break;
    }
    case 2: {
        V2 g = FindRingPosition(name, 6);
        map_marker = AddTrackMapIcon(&g, art, 2);
        break;
    }
    default:
        GamePanic("Unknown difficulty specification in Ring Challenge mode");
        break;
    }
}

// Unused: (see top). Would make set the arena's curSet (unless there is no master or b is not 0), activate that set's
// objects and ring set and move the track map marker to its ring (ShowSetGems).
void StartRingChalSet(int a, int b, int set) {
    RingChalMaster* m = gRingChalMaster;
    if (!m || b != 0) {
        return;
    }
    m->arena.curSet = set;
    m->arena.ActivateObjSet();
    m->arena.ActivateRingSet();
    m->arena.ShowSetGems();
}

// Deletes the pre-race sound and the player records and shuts the rings down.
inline RingChalMaster::~RingChalMaster(void) {
    int i;
    if (sPreRace) {
        delete sPreRace;
    }
    for (i = 0; i < players.count; i++) {
        delete players[i];
    }
    gRingChalMaster = 0;
    ShutdownRings();
}


// One player's ring step, skipped while the player is stuck or the run is done (then it drops the map marker). Closes
// the set on a hit or once the truck is past the ring, then moves on; else follows the set's teleport chain.
inline void Arena::Step(PlayerData* player) {
    char name[0x1E];
    SetName(name, 0x1E);
    if (!player->Stuck() && !done) {
        CarBody* car = player->Car();
        int hit;
        int passed;
        stats->At(curSet)->score = timer.Get();
        hit = CountPlayerRingEffects(car->Rings());
        passed = CountRingsPassedByPlayer(name, car->Rings());
        if (passed == 0 && !ringSetActive) {
            ringSetActive = 1;
            ActivateRingSet();
        }
        if (ringSetActive && map_marker == -1) {
            ShowSetGems();
        }
        // Every shipped set has one ring, so being past it alone closes the set (the Air() term never decides).
        // On closing a set, raise difficulty up to 2 for a hit or lower it toward 0 for a miss.
        if ((hit > 0 || passed == CountRingsNamed(name) || (passed > 0 && car->Air() > 1)) && ringSetActive) {
            stats->At(curSet)->time = Time();
            Deactivate(curSet);
            if (hit > 0) {
                stats->At(curSet)->done = 1;
                display_score = total_score;
                total_score += stats->At(curSet)->best;
                difficulty++;
                if (difficulty > 2) {
                    difficulty = 2;
                }
                if (sRingHit) {
                    if (sRingHit->Playing()) {
                        StopGameSound(sRingHit);
                    }
                    sRingHit->Play();
                }
                if (sCheerHit) {
                    if (sCheerHit->Playing()) {
                        StopGameSound(sCheerHit);
                    }
                    sCheerHit->Play();
                }
                if (stats->At(curSet)->best == 10 || stats->At(curSet)->best == 15) {
                    if (sLongCheer) {
                        sLongCheer->Play();
                    }
                }
            } else {
                if (--difficulty < 0) {
                    difficulty = 0;
                }
            }
            // Advance even after a miss, marking the challenge complete on the last set.
            if (curSet < nSets - 1) {
                ringSetActive = 0;
                curSet++;
                stats->At(curSet)->best = PointValue();
                ActivateObjSet();
            } else {
                complete = 1;
                done = 1;
            }
        } else {
            sets->At(curSet)->CheckTeleport(car);
        }
    } else if (map_marker != -1) {
        ClearGems();
    }
}

// The panic message inside names this function (Freestyle::get_ring_point_value_from_difficulty).
static inline int RingLevelFromPoints(int points) {
    switch (points) {
    case 5:
        return 0;
    case 10:
        return 1;
    case 15:
        return 2;
    default:
        GamePanic("Freestyle::get_ring_point_value_from_difficulty - Unknown point value mapping");
        return 0;
    }
}

// Until done: steps star_pulse_time by a frame (wrapping past 1.75 s) and, from the green flag, the timer down, setting
// done when it runs out. If curSet > 0: for the set just played (curSet - 1; curSet if complete) counts display_score
// up to total_score a point at a time with rctally.sfx looping, and fades longcheer.sfx out after a 10 or 15 point set.
inline void Arena::Tally(void) {
    if (!done) {
        star_pulse_time += kFrameTime;
        if (star_pulse_time > 1.75f) {
            star_pulse_time = 0.0f;
        }
        if (timer.Expired()) {
            done = 1;
        } else if (GetTimeToGreenFlag() <= 0.0f) {
            timer.t -= kFrameTime;
        }
    }
    if (curSet > 0) {
        int k = curSet - 1;
        if (complete) {
            k = curSet;
        }
        if (display_score < total_score && stats->At(k)->done) {
            int gap = total_score - display_score;
            f32 age = Time() - stats->At(k)->time;
            f32 lo = 0.3f + (0.2f + 0.05f * stats->At(k)->best) + 0.05f * (stats->At(k)->best - gap);
            int n = LerpRange(lo, 0.25f + lo, 0.0f, 1.0f, age);
            if (n) {
                display_score += n;
                GameSound* tally = sTally;
                if (tally && !tally->playing && display_score != total_score) {
                    tally->stop = 0;
                    tally->loop = 1;
                    tally->start = 1;
                }
                if (display_score == total_score && (tally = sTally) && tally->playing) {
                    tally->stop = 1;
                    tally->restart = 0;
                }
            }
        }
        if (sLongCheer && stats->data[k].done) {
            SetStat* sc = &stats->data[k];
            f32 a = 0.0f;
            f32 b = 0.0f;
            switch (RingLevelFromPoints(sc->best)) {
            case 1:
                a = 0.8f;
                b = 1.0f;
                break;
            case 2:
                a = 1.0f;
                b = 2.5f;
                break;
            }
            if (!NearZeroF(a)) {
                f32 v = LerpRange(0.0f, b, a, 0.0f, gPhysicsTime - stats->data[k].time);
                sLongCheer->SetVolume(v);
            }
        }
    }
}

// Restarts Ring Challenge at the first set. The earned and shown star totals return to zero, the run counts as
// unfinished again and the clock goes back to 120 seconds in Finland or 130 in Fiji. Resets all six object sets,
// clears each set's results and shows the first set's objects, ring and map marker. The first ring is worth five
// stars on Normal and fifteen on Super. Stops any loaded ring hit, long cheer, tally, hit cheer, missed flag,
// level-up and failure sounds.
inline void Arena::Reset(void) {
    if (initial_difficulty == 0) {
        difficulty = 0;
    } else {
        difficulty = 2;
    }
    curSet = 0;
    display_score = 0;
    total_score = 0;
    complete = 0;
    done = 0;
    ringSetActive = 1;
    star_pulse_time = 0.0f;
    if (nFiles < nSets) {
        DebugPrint("WARNING: There are less Freestyle object sets than Freestyle ring sets");
    }
    timer.Reset();
    for (int i = 0; i < nSets; i++) {
        Deactivate(i);
    }
    for (int i = 0; i < nFiles; i++) {
        sets->At(i)->Reset();
    }
    ClearGems();
    if (curSet >= 0 && curSet < nSets) {
        ActivateObjSet();
        ActivateRingSet();
        ShowSetGems();
    }
    for (int i = 0; i < stats->Count(); i++) {
        stats->At(i)->done = 0;
        stats->At(i)->best = -1;
        stats->At(i)->time = -100.0f;
        stats->At(i)->score = -100.0f;
    }
    stats->At(curSet)->best = PointValue();
    if (sRingHit) {
        StopGameSound(sRingHit);
    }
    if (sLongCheer) {
        StopGameSound(sLongCheer);
    }
    if (sTally) {
        StopGameSound(sTally);
    }
    if (sCheerHit) {
        StopGameSound(sCheerHit);
    }
    if (sMissFlag) {
        StopGameSound(sMissFlag);
    }
    if (sLevelUp) {
        StopGameSound(sLevelUp);
    }
    if (sFail) {
        StopGameSound(sFail);
    }
}

// Resets the players, the ring system, the arena and the results, and stops the pre-race sound.
inline void RingChalMaster::Reset(void) {
    for (int i = 0; i < players.count; i++) {
        PlayerData* pd = players[i];
        pd->Reset();
    }
    ResetRingSystem();
    arena.Reset();
    active = 1;
    finish_time = -100.0f;
    results.Reset();
    StopSound(sPreRace);
    prerace_sound_started = 0;
}


// 5, 10 or 15 for difficulty 0, 1 or 2; any other is fatal.
inline int Arena::PointValue(void) {
    switch (difficulty) {
    case 0:
        return 5;
    case 1:
        return 10;
    case 2:
        return 15;
    default:
        GamePanic("Unknown point value specification in Ring Challenge mode");
        return 0;
    }
}


// Marks the set not active and clears its teleport index and the triggered flag of each teleport.
inline void ObjSet::Reset(void) {
    int i;
    active = 0;
    time = -100.0f;
    teleport_index = 0;
    for (i = 0; i < teles->count; i++) {
        teles->data[i].triggered = 0;
    }
}

// Disables the ring set of the current set's name and, for set i when it exists, marks it not active and disables its
// objects; clears the gems.
inline void Arena::Deactivate(int i) {
    char name[0x1E];
    SetName(name, 0x1E);
    FindAndDisableRingSet(name);
    if (i < nFiles) {
        ObjSet* s = sets->At(i);
        s->active = 0;
        s->time = gPhysicsTime;
        s->DisableObjects();
    }
    ClearGems();
}

// Restores the full configured time to the ring challenge countdown on arena reset.
inline void ArenaTimer::Reset(void) { t = limit; }

// Returns the challenge-wide active flag for any car. It clears after the finish score and time are recorded.
inline int RingChalMaster::IsCarActive(int car) const { return active; }

// Fills the standings with each player's score (the stars, no time bonus), place 1 and status 0; isRingChallenge is
// set to 1, but nothing reads it.
inline void RingChalMaster::FillResults(RaceStandings* out_results) {
    int i;
    out_results->count = players.count;
    out_results->player_count = GetPhysPlayerCount();
    out_results->leader_done = 1;
    out_results->unfinished = 0;
    for (i = 0; i < players.count; i++) {
        out_results->entries[i].driver = i;
        out_results->entries[i].status = 0;
        out_results->entries[i].score = players[i]->score;
        out_results->entries[i].place = 1;
        out_results->isRingChallenge = 1;
    }
}

// Opens the ring-challenge results overlay and loads its ArtAnim layout.
inline void RingResults::Open(void) {
    layout = new ("ArtAnimManager") ArtAnimManager(1);
    Load();
    Reset();
}

// Loads freestyle.val as the challenge layout and opens the results overlay.
inline void RingChalMaster::LoadOverlays(void) {
    layout = LoadOverlayLayout("freestyle.val");
    results.Open();
}


// Runs UpdateDashHelper while the time to the green flag is under 4.4 s. Unless a tutorial task is active, draws
// "PreRaceOverlay:STARS_NEEDED" with the passing grade's score threshold (and the view car's score overlays) under
// 6.75 s and "PreRaceOverlay:TIME_LIMIT" with the stopwatch and arena.timer.t under 5.5 s, each easing in. Returns 1.
inline int RingChalMaster::DrawIntro(int view) {
    f32 t = GetRaceProgress()->time;
    f32 end0 = 6.75f;
    f32 in0 = end0 - 0.8f;
    f32 full0 = in0 - 0.3f;
    f32 end1 = full0 - 0.15f;
    f32 in1 = end1 - 0.8f;
    f32 full1 = in1 - 0.3f;
    TextElem* text_elem = layout->Find("intro_head_0");
    TextElem* h1 = layout->Find("intro_head_1");
    if (t < full1) {
        UpdateDashHelper();
    }
    if (!IsTutorialTaskActive()) {
        if (t < end0) {
            f32 k = LerpRange(in0, full0, 0.0f, 1.0f, t);
            TextElem* body = layout->Find("star_body_0");
            TextElem* denom = layout->Find("star_body_1");
            DrawScoreOverlays(GetViewCar(view), 0);
            if (text_elem && h1 && body && denom) {
                char buf[0x14];
                text_elem->DrawBlendedElement(h1, Ease(k), GetLocalizedString("PreRaceOverlay:STARS_NEEDED"));
                FormatIntegerBuffer(buf, sizeof(buf), GetGradeScoreThreshold(GetPassingGrade()));
                TextElem e;
                e = *body;
                e.pos.x -= 0.5f * GetTextElemWidth(&e, buf);
                e.DrawBlendedElement(denom, Ease(k), buf);
            }
        }
        if (t < end1) {
            f32 k;
            TextElem* timer;
            DrawLayoutArtByName(layout, "stop_watch_art", "stop_watch_artset", 0);
            k = LerpRange(in1, full1, 0.0f, 1.0f, t);
            TextElem* body = layout->Find("time_body_0");
            timer = layout->Find("timer");
            if (text_elem && h1 && body && timer) {
                char buf[0x14];
                text_elem->DrawBlendedElement(h1, Ease(k), GetLocalizedString("PreRaceOverlay:TIME_LIMIT"));
                FormatRaceTime(buf, sizeof(buf), arena.timer.t);
                TextElem e;
                e = *body;
                e.pos.x += 0.5f * GetTextElemWidth(&e, buf);
                e.DrawBlendedElement(timer, Ease(k), buf);
            }
        }
    }
    return 1;
}

// Supplies the 7.75-second ring intro used for normal start timing and the checks for stuck cars and arena updates.
inline f32 RingChalMaster::GetIntroTime(void) { return 7.75f; }

// Adds "a_ring_finish.val" to the layout as finish_animation, bound to the four result events, the text buffers and
// difficulty_level (the difficulty level + 1); puts starting text in four buffers and makes the six result sounds
// (pr_ringchal1.sfx, pr_ringchal1_nobonus.sfx, pr_ringchal2.sfx, pr_transition.sfx, levelup.sfx, timeout.sfx).
inline void RingResults::Load(void) {
    BindChallengeResults(this);
    sBonus = CreateSound2D("pr_ringchal1.sfx", kSndClassCountdown);
    sNoBonus = CreateSound2D("pr_ringchal1_nobonus.sfx", kSndClassCountdown);
    result_sound = CreateSound2D("pr_ringchal2.sfx", kSndClassCountdown);
    transition_sound = CreateSound2D("pr_transition.sfx", kSndClassCountdown);
    levelup_sound = CreateSound2D("levelup.sfx", kSndClassCountdown);
    timeout_sound = CreateSound2D("timeout.sfx", kSndClassCountdown);
}

// Draws the type 1 (model) objects of every active object set; a set that went inactive less than 0.25 s ago is
// drawn fading out (alpha 1 to 0, skipped once under 0.01).
inline void Arena::DrawModels(void) {
    ObjSet* s;
    int j;
    int k;
    int i;
    for (i = 0; i < nFiles; i++) {
        s = &sets->data[i];
        if (s->active) {
            for (j = 0; j < s->infos->count; j++) {
                ObjInfo* o = &s->infos->data[j];
                if (o->type == 1) {
                    DrawWholeModel(o->model, &o->mtx);
                }
            }
        } else if (!s->active) {
            f32 t = gPhysicsTime - s->time;
            if (t < 0.25f) {
                f32 a = LerpRange(0.0f, 0.25f, 1.0f, 0.0f, t);
                if (a > 0.01f) {
                    SetDrawAlpha(a);
                    for (k = 0; k < s->infos->count; k++) {
                        ObjInfo* o = &s->infos->data[k];
                        if (o->type == 1) {
                            DrawWholeModel(o->model, &o->mtx);
                        }
                    }
                    ResetTevAlpha();
                }
            }
        }
    }
}

// Draws the arena's active models and those still fading out after a set becomes inactive.
inline void RingChalMaster::DrawModels(void) {
    arena.DrawModels();
}

// Draws all the ring sets unless some player is stuck.
inline void RingChalMaster::DrawEffects(void) {
    int any = 0;
    int i;
    for (i = 0; i < players.count; i++) {
        if (players[i]->Stuck()) {
            any = 1;
            break;
        }
    }
    if (!any) {
        UpdateRingSet();
    }
}

// Reuses the ring timer and set markers in replay, adding the score overlay if the view's car has player data.
inline void RingChalMaster::DrawReplayOverlay(int view) { DrawOverlay(view); }

// The race HUD parts for every view, 0x1408: heat gauge (8), Reset prompt (0x400) and map (0x1000).
inline int RingChalMaster::GetOverlayFlags(int p) { return 0x1408; }


// Reports completion only after the green flag has started, the arena is done and the master is inactive.
inline int RingChalMaster::IsDone(void) const {
    return HasGreenFlagStarted() && arena.done && !active;
}

// Whether the challenge is done and the results are in state 2.
inline int RingChalMaster::CanContinue(void) const {
    if (IsDone()) {
        return results.state == 2;
    }
    return 0;
}

// Enables the ring challenge's own finish sequence before the results menu.
inline int RingChalMaster::HasClosure(void) { return 1; }

// Draws DrawOverlay for 2.25 s after finish_time, then only while results.accept_skip is set, plus the results layout
// if there is one; adds DrawContinueOverlay when CanContinue(). Returns 0 once results.state is 4.
inline int RingChalMaster::DrawClosure(int view) const {
    if (gPhysicsTime - finish_time < 2.25f) {
        DrawOverlay(view);
    } else {
        if (results.accept_skip) {
            DrawOverlay(view);
        }
        if (results.layout) {
            results.layout->Draw(0);
        }
    }
    if (CanContinue()) {
        DrawContinueOverlay();
    }
    return results.state != 4;
}

// Key 'X' while CanContinue() sets results.continue_pressed and returns 1; otherwise, while the results are active
// (state not 0), it calls results.SkipTimeBonus and returns 1; else it returns 0.
inline int RingChalMaster::HandleKey(int p, int key) {
    if (CanContinue() && key == 'X') {
        if (results.state == 2) {
            results.continue_pressed = 1;
        }
        return 1;
    }
    if (results.Active()) {
        results.SkipTimeBonus();
        return 1;
    }
    return 0;
}

// Reports player control until the arena is done, regardless of car index.
inline int RingChalMaster::IsPlayerDriving(int car) { return !arena.done; }

// Ignores the requested race place: TeleportCarToTrack, which takes GetRespawn's teleport spot first.
inline void RingChalMaster::RespawnCarNearPlace(int car, int b) { TeleportCarToTrack(car); }

// Clears players[car]'s stuck state. If the current set's teleport at teleport_index is triggered, fills respawn at the
// next teleport (the same one if it is the last), Mph(60.0f) along its rot.z and Ft(25.0f) up, and returns 1; else 0.
inline int RingChalMaster::GetRespawn(int car, Respawn* respawn, int c) {
    PlayerData* p = players[car];
    p->ClearStuck();
    if (arena.curSet < arena.nFiles) {
        ObjSet* s = CurrentSet(&arena);
        if (s->teles && s->teles->count > 0 && s->teles->data[s->teleport_index].triggered) {
            ObjTeleport* t = s->Next();
            PlaceCarAtTeleport(respawn, t);
            ScaleVector(&respawn->vel, t->mtx.rot.z, Mph(60.0f));
            respawn->place.pos.y += Ft(25.0f);
            return 1;
        }
        return 0;
    }
    return 0;
}

// Unloads the results overlay before deleting the challenge layout.
inline void RingChalMaster::UnloadOverlays(void) {
    results.Unload();
    delete layout;
}


// Returns 1 and writes the stuck result while the current teleport is triggered. Moving outside the final
// teleport clears its trigger and returns 0. No active trigger also returns 0.
static inline int TeleCheck(Arena& arena, PlayerData* player, u8* out) {
    ObjSet* s;
    if (arena.curSet < arena.nFiles) {
        s = CurrentSet(&arena);
        if (s->teles && s->teles->count > 0 && s->teles->data[s->teleport_index].triggered) {
            CarBody* race_car = GetRaceCarRec(player->index);
            ObjTeleport* t = s->Current();
            V2C a;
            V2C b;
            a.SetXZ(t->mtx.pos);
            b.SetXZ(race_car->mtx.pos);
            f64 wide = sqrt(DistanceSquared2D(a, b));
            f32 radius = t->radius;
            f32 distance = (f32)wide;
            bool outside = distance > radius;
            int behind = PSVECDotProduct(&t->mtx.rot.z, &race_car->mtx.rot.z) < 0.0f;
            if (s->teleport_index == s->teles->count - 1 && outside) {
                s->teles->data[s->teleport_index].triggered = 0;
            } else {
                if (outside || behind) {
                    if (!player->Stuck()) {
                        player->SetStuck();
                    }
                    if (player->stuck_time > 2.0f) {
                        *out = 1;
                    } else {
                        *out = 0;
                    }
                } else {
                    player->ClearStuck();
                    *out = 0;
                }
                return 1;
            }
        }
        return 0;
    }
    return 0;
}


// The driver's "cannot progress" flag (Flags() bit 0x10, set by HybridDriver::Flags in playcar.cpp) starts the
// player's stuck timer; when the flag goes away the timer is cleared.
inline void RingChalMaster::PadStuck(int car, CarBody* race_car) {
    SpringCar* s = (SpringCar*)race_car;
    if ((s->ctl->Flags() & 0x10) && !players[car]->Stuck()) {
        players[car]->SetStuck();
    } else if (!(s->ctl->Flags() & 0x10) && players[car]->Stuck()) {
        players[car]->ClearStuck();
    }
}

// Returns 0 unless gPhysicsTime is past GetIntroTime(), arena.complete is clear and the car's damage is near zero;
// then returns TeleCheck's result (*out is set only when it is 1), and when that is 0 for a 'PCAR' car runs PadStuck.
inline int RingChalMaster::CheckCarStuck(int car, u8* out) {
    int r = 0;
    f32 now = gPhysicsTime;
    if (now > GetIntroTime() && !arena.complete) {
        if (NearZero(GetRaceCarRec(players[car]->index)->damage)) {
            r = TeleCheck(arena, players[car], out);
            if (!r) {
                if ((u32)GetRaceCarRec(players[car]->index)->type == 'PCAR') {
                    PadStuck(car, GetRaceCarRec(players[car]->index));
                }
            }
        }
    }
    return r;
}

// Writes the two components of a minus b to r.
static inline void Sub(V2& r, const V2& a, const V2& b) {
    r.x = a.x - b.x;
    r.y = a.y - b.y;
}


// Scales the 2D vector in place by the reciprocal of its length without checking for zero.
static inline void Normalize(V2& v) {
    f32 inv = 1.0f / (f32)sqrt(Len2(v.x, v.y));
    ScaleVector2f(&v, &v, inv);
}


// Places car idx by the event's "start_pos_<idx>" triangle (bound0-2): at the midpoint of its longest side facing the
// opposite corner or, unless "on_racingline" is 0, at its place on racing line 0 facing along the line; set on the
// ground, moving along its heading at "speed" mph. Returns 1, or 0 when there is no event node or no such triangle.
inline int RingChalMaster::GetStartPosition(Respawn* out, int idx, int c) {
    int k;
    ValueNode* cfg = GetRaceEventInfo()->node;
    if (cfg) {
        char name[0x10];
        ValueNode* node;
        SafeSprintf(name, 0x10, "start_pos_%i", idx);
        node = cfg->FindChild(name);
        if (node) {
            V2 pts[3];
            V2 mid;
            V2 dir;
            mid.x = 0.0f;
            mid.y = 0.0f;
            dir.x = 0.0f;
            dir.y = 0.0f;
            k = LongestTriangleSide(node, pts, &mid);
            Sub(dir, pts[(k + 2) % 3], mid);
            Normalize(dir);
            if (node->GetBool("on_racingline", 1)) {
                CenterLine lf;
                lf.SetLine(GetRacingLines()->GetRacingLine(0));
                ILPos pos;
                pos.seg = 0;
                pos.mode = 10000;
                pos.t = 0.0f;
                lf.Locate(&mid, 0, &pos, 0);
                mid.x = Lerp(pos.seg->pos.x, pos.seg->next->pos.x, pos.t);
                mid.y = Lerp(pos.seg->pos.y, pos.seg->next->pos.y, pos.t);
                dir.x = Lerp(pos.seg->dir.x, pos.seg->next->dir.x, pos.t);
                dir.y = Lerp(pos.seg->dir.y, pos.seg->next->dir.y, pos.t);
                Normalize(dir);
            }
            PlaceCarOnGround(out, &mid, &dir);
            f32 s = (4.0f / 9.0f) * node->GetFloat("speed", 0.0f);
            ScaleVector(&out->vel, out->place.rot.z, s);
            return 1;
        }
    }
    return 0;
}

#define ALPHA(c, v) ((c) = ((int)(255.0f * (v)) << 24) | ((c) & 0xFFFFFF))

// The set list and the ring graphics. Everything but the score overlay; the stack puts its locals in rising order.
inline void RingChalMaster::DrawRings(void) const {
    TextElem* setScore;
    GartElem* setIcon;
    GartElem* arrowIcon;
    GartElem* starScore;
    GartElem* target;
    GartElem* next;
    int s;
    int i;
    int n;
    int j;
    TextElem* text_elem;
    ILayout* l = layout;
    // Draw challenge timer and look up ring-set HUD layout elements.
    arena.timer.Draw(l);
    setScore = l->Find("ring_set_score");
    setIcon = l->FindGart("ring_set_icon");
    arrowIcon = l->FindGart("arrow_icon");
    starScore = l->FindGart("star_score");
    // Draw each set row: star icon, completed score/flying stars, or active pulse.
    for (i = 0; i < arena.nSets; i++) {
        GartElem icon = *setIcon;
        TextElem txt = *setScore;
        f32 dt;
        dt = Time() - arena.stats->At(i)->time;
        icon.pos.y += i * 40;
        txt.pos.y += i * 40;
        if (i > arena.curSet) {
            icon.color = 0x66FFFFFF;
        }
        DrawLayoutArtPart(l, &icon, "star_art", 0);
        if (i < arena.curSet || arena.complete) {
            n = 0;
            if (arena.stats->At(i)->done) {
                f32 a;
                f32 b;
                n = dt / 0.05f;
                if (n > arena.stats->At(i)->best) {
                    n = arena.stats->At(i)->best;
                }
                // Stars line up first, then leave for the counter at 0.05-second intervals
                a = 0.2f + 0.05f * arena.stats->At(i)->best;
                b = 0.25f + 0.05f * arena.stats->At(i)->best;
                if (dt < b + (0.3f + a)) {
                    f32 sx = icon.pos.x;
                    f32 sy = icon.pos.y;
                    f32 x0 = starScore->pos.x - icon.w * (arena.stats->At(i)->best / 2.0f);
                    f32 y0 = starScore->pos.y;
                    f32 cx = l->Find("score_counter")->pos.x;
                    f32 cy = l->Find("score_counter")->pos.y;
                    for (j = 0; j < arena.stats->At(i)->best; j++) {
                        GartElem star = *starScore;
                        if (dt < a) {
                            f32 k = LerpRange(0.05f * j, 0.2f + 0.05f * j, 0.0f, 1.0f, dt);
                            star.pos.x = Lerp(sx, x0 + j * star.w, Ease(k));
                            star.pos.y = Lerp(sy, y0, Ease(k));
                            ALPHA(star.color, k);
                        } else if (dt > 0.3f + a + 0.05f * j && dt - (0.3f + a) < b) {
                            f32 u = dt - a - 0.3f;
                            if (u > 0.05f * j) {
                                f32 k = LerpRange(0.0f, 0.25f, 0.0f, 1.0f, u - 0.05f * j);
                                f32 k2 = LerpRange(0.0f, 0.2f, 0.0f, 1.0f, u - 0.05f * j);
                                star.pos.x = Lerp(x0 + j * star.w, cx, k);
                                star.pos.y = Lerp(y0, cy, k);
                                ALPHA(star.color, 1.0f - k2);
                            }
                        } else {
                            star.color = 0xFFFFFFFF;
                            star.pos.y = y0;
                            star.pos.x = x0 + j * star.w;
                        }
                        DrawLayoutArtPart(l, &star, "star_art", 0);
                    }
                }
                if (dt < 0.2f) {
                    f32 k = LerpRange(0.0f, 0.2f, 0.0f, 1.0f, dt);
                    txt.scale = Lerp(4.0f, txt.scale, k);
                    ALPHA(txt.color, k);
                }
            }
            DrawTextElementf(&txt, "%i", n);
        } else if (i == arena.curSet && !arena.done) {
            f32 k;
            GartElem hl = icon;
            k = LerpRange(0.0f, 0.75f, 0.0f, 1.0f, arena.star_pulse_time);
            hl.w = Lerp(icon.w, 2.5f * icon.w, k);
            hl.h = Lerp(icon.h, 2.5f * icon.h, k);
            hl.pos.x = Lerp(icon.pos.x, icon.pos.x - (2.5f * icon.w - icon.w) / 2.0f, k);
            hl.pos.y = Lerp(icon.pos.y, icon.pos.y - (2.5f * icon.h - icon.h) / 2.0f, k);
            ALPHA(hl.color, 1.0f - k);
            DrawLayoutArtPart(l, &hl, "star_art", 0);
        }
        // Animate post-set hit/miss banner text and follow-up "next ring" prompt.
        if (dt < 3.4f) {
            text_elem = l->Find("next_ring");
            TextElem* msg;
            if (arena.stats->At(i)->done) {
                msg = l->Find("ring_hit");
            } else {
                msg = l->Find("all_rings_missed");
            }
            if (msg) {
                TextElem m = *msg;
                if (dt < 0.1f) {
                    f32 k;
                    if (!arena.sMissFlag->Playing()) {
                        arena.sMissFlag->Play();
                    }
                    k = LerpRange(0.0f, 0.1f, 0.0f, 1.0f, dt);
                    m.scale = Lerp(10.0f, m.scale, k);
                    ALPHA(m.color, k);
                } else if (dt > 1.6f) {
                    f32 k = LerpRange(1.5f, 1.6f, 0.0f, 1.0f, dt);
                    ALPHA(m.color, 1.0f - k);
                }
                DrawTextElemDefault(&m);
            }
            if (dt > 1.7f && text_elem && !arena.done) {
                TextElem n = *text_elem;
                f32 d2 = dt - 1.7f;
                if (d2 < 0.1f) {
                    f32 k;
                    if (!arena.sMissFlag->Playing()) {
                        arena.sMissFlag->Play();
                    }
                    k = LerpRange(0.0f, 0.1f, 0.0f, 1.0f, d2);
                    n.scale = Lerp(10.0f, n.scale, k);
                    ALPHA(n.color, k);
                } else if (d2 > 1.6f) {
                    f32 k = LerpRange(1.6f, 1.7f, 0.0f, 1.0f, d2);
                    n.scale = Lerp(n.scale, 10.0f, k);
                    ALPHA(n.color, 1.0f - k);
                }
                DrawTextElemDefault(&n);
            }
        }
    }
    // Draw current-set pointer arrow, easing downward when advancing sets.
    if (!arena.done) {
        GartElem arrow = *arrowIcon;
        if (arena.curSet > 0) {
            f32 k = LerpRange(0.0f, 0.1f, 0.0f, 1.0f, Time() - arena.stats->At(arena.curSet - 1)->time);
            arrow.pos.y =
                Lerp(arrowIcon->pos.y + (arena.curSet - 1) * 40, arrowIcon->pos.y + arena.curSet * 40, Ease(k));
        }
        DrawLayoutArtPart(l, &arrow, "arrow_art", 0);
    }
    if (IsWidescreen()) {
        target = l->FindGart("target_ring_ws");
    } else {
        target = l->FindGart("target_ring");
    }
    next = l->FindGart("next_ring");
    GartElem tr = *target;
    s = arena.curSet;
    // On set advance, play sound and animate next ring scaling and sliding to target.
    if (arena.curSet > 0 && !arena.done) {
        f32 k = 1.7f + 0.2f;
        f32 a = Time() - arena.stats->At(arena.curSet - 1)->time;
        f32 d = a - k;
        if (Time() - arena.stats->At(arena.curSet - 1)->time > 0.0f && d <= 2.2f) {
            s = arena.curSet - 1;
        }
        if (d >= 0.0f) {
            GartElem nx = *next;
            if (d <= 0.15f) {
                f32 k;
                if (arena.stats->At(arena.curSet - 1)->done) {
                    if (!arena.sLevelUp->Playing()) {
                        arena.sLevelUp->Play();
                    }
                } else {
                    if (!arena.sFail->Playing()) {
                        arena.sFail->Play();
                    }
                }
                k = LerpRange(0.0f, 0.15f, 0.0f, 1.0f, d);
                ALPHA(nx.color, k);
                nx.w = Lerp(10.0f * next->w, next->w, k);
                nx.h = Lerp(10.0f * next->h, next->h, k);
                nx.pos.x = Lerp(next->pos.x - 10.0f * next->w / 2.0f, next->pos.x, k);
                nx.pos.y = Lerp(next->pos.y - 10.0f * next->h / 2.0f, next->pos.y, k);
            }
            if (d > 1.35f) {
                f32 k = LerpRange(1.35f, 1.7f + 0.2f, 0.0f, 1.0f, d);
                nx.pos.x = Lerp(next->pos.x, target->pos.x, Ease(k));
                nx.pos.y = Lerp(next->pos.y, target->pos.y, Ease(k));
                ALPHA(tr.color, 1.0f - LerpRange(1.5f, 1.65f, 0.0f, 1.0f, d));
            }
            switch (arena.stats->At(arena.curSet)->best) {
            case 15:
                DrawLayoutArtPart(l, &nx, "ring_15_art", 0);
                break;
            case 10:
                DrawLayoutArtPart(l, &nx, "ring_10_art", 0);
                break;
            case 5:
                DrawLayoutArtPart(l, &nx, "ring_5_art", 0);
                break;
            }
        }
    }
    // Draw the active target ring graphic (5, 10, or 15) and its label.
    if (!arena.done) {
        switch (arena.stats->At(s)->best) {
        case 15:
            DrawLayoutArtPart(l, &tr, "ring_15_art", 0);
            break;
        case 10:
            DrawLayoutArtPart(l, &tr, "ring_10_art", 0);
            break;
        case 5:
            DrawLayoutArtPart(l, &tr, "ring_5_art", 0);
            break;
        }
        DrawText(l, "ring_label");
    }
}

// Draws the view car's score overlays when it has a player record, then the rings.
inline void RingChalMaster::DrawOverlay(int view) const {
    PlayerData* p = players.data[GetViewCar(view)];
    if (p) {
        DrawScoreOverlays(p->index, p->score);
    }
    DrawRings();
}

// Formats MaxF(0, t) as race time. Draws part 0 if both art lookups succeed and the time if timer exists.
inline void ArenaTimer::Draw(ILayout* layout) const {
    char buf[0x20];
    FormatRaceTime(buf, 0x20, MaxF(0.0f, t));
    DrawLayoutArtByName(layout, "stop_watch_art", "stop_watch_artset", 0);
    PrintLayoutText(layout, "timer", "%s", buf);
}

// Starts chal_prerace.sfx once under 6.75 s to the green flag (one player, no tutorial or replay). After the intro:
// steps the arena per player, copies display_score to the scores, at the arena's end records the score (total_score
// plus the whole seconds left), grade and results text once, and runs Tally; 2.25 s after the finish, updates results.
inline void RingChalMaster::Update(void) {
    f32 rt = GetTimeToGreenFlag();
    if (!prerace_sound_started && rt < 6.75f) {
        prerace_sound_started = 1;
        if (sPreRace && !IsTutorialTaskActive() && GetPhysPlayerCount() == 1 && !IsReplayScreenActive()) {
            GameSound* pre = sPreRace;
            pre->start = 1;
            pre->loop = 0;
            pre->stop = 0;
        }
    }
    f32 now = gPhysicsTime;
    if (now > GetIntroTime() && arena.nSets > 0) {
        int i;
        for (i = 0; i < players.count; i++) {
            if (!IsDone()) {
                if (players[i]->Stuck()) {
                    players[i]->stuck_time += kFrameTime;
                }
                arena.Step(players[i]);
            }
            PlayerData* p = players[i];
            if (p->score != arena.display_score) {
                p->score = arena.display_score;
            }
            if (active && arena.done) {
                if (finish_time < 0.0f) {
                    finish_time = gPhysicsTime;
                }
                if (arena.complete) {
                    SafeStrCopy(results.challenge_complete_1, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_1"),
                                0x14);
                    SafeStrCopy(results.challenge_complete_2, GetLocalizedString("ResultsOverlay:CHALLENGE_COMPLETE_2"),
                                0x14);
                    SafeStrCopy(results.outOfTimeText, "", 0x14);
                } else {
                    SafeStrCopy(results.outOfTimeText, GetLocalizedString("ResultsOverlay:TIMED_OUT"), 0x14);
                    SafeStrCopy(results.challenge_complete_1, "", 0x14);
                    SafeStrCopy(results.challenge_complete_2, "", 0x14);
                }
                // Remaining time in whole seconds (used for both grade and final score).
                int gradeSecs = (int)arena.timer.t;
                int secs = (int)arena.timer.t;
                int total = arena.total_score;
                PushRaceScoreAndGrade(i, total + secs, FindGradeForScore(total + gradeSecs));
                RecordAwardRaceTime(i, 1, arena.timer.t);
                active = 0;
            }
        }
        arena.Tally();
    }
    if (IsDone() && !(gPhysicsTime - finish_time < 2.25f)) {
        int secs = (int)arena.timer.t;
        results.Update(arena.total_score + secs, arena.total_score, secs);
    }
}

// When the car's x/z position comes within the next teleport's radius, moves teleport_index on to it, clearing the
// old teleport's triggered flag and setting the new one's.
inline void ObjSet::CheckTeleport(CollVolume* car) {
    ObjTeleport* data;
    ObjTeleport* t;
    int cur = teleport_index;
    int next = cur + 1;
    if (next < teles->count) {
        data = teles->data;
        t = &data[next];
        V2C a;
        V2C b;
        V2 d;
        f32 dx;
        f32 dz;
        a.SetXZ(t->mtx.pos);

        b.SetXZ(car->mtx.pos);
        dx = a.x - b.x;
        dz = a.y - b.y;
        d.x = dx;
        d.y = dz;
        f32 distance = sqrt(Len2(d.x, d.y));
        f32 radius = t->radius;
        if (distance < radius) {
            data[cur].triggered = 0;
            teleport_index = next;
            Current()->triggered = 1;
        }
    }
}

// Identifies whose ring effects and named-ring passes to count. The returned value is the car index.
inline s32 CarBody::Rings(void) { return index; }  // player index used by ring counters

// Supplies the countdown value stored as the current ring set's score.
inline f32 ArenaTimer::Get(void) { return t; }

// Looks up the race car for this player so the arena can check its ring progress.
inline CarBody* PlayerData::Car(void) { return GetRaceCarRec(index); }

// Reports the player's stuck flag. It blocks that player's ring step and can pause ring updates for everyone.
inline int PlayerData::Stuck(void) { return stuck; }



// Reads physics time for recording a ring set's end and timing score and marker animations.
static inline f32 Time(void) { return gPhysicsTime; }
