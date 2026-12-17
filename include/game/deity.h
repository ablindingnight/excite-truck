#ifndef GAME_DEITY_H
#define GAME_DEITY_H
// The race director's per-car record (deity.cpp's DeityCar): the car's race state (DState, returned by State()),
// its line position on the ideal and racing lines, its followers and its car. One declaration for every unit (port
// ODR work, 2026-11-16). Names unproven.
#include "game/common.h"
#include "game/centerline.h"
#include "game/ilpos.h"

#ifdef __cplusplus
struct EventDesc;
#endif

#ifdef __cplusplus
struct RaceStandings;
struct StatePacket;
#endif

class LineFollower;
class IdealFollower;
class DCar;

// Grid slot: the car in front in the same column and the column offset.
struct DGridSlot {
    DCar* ahead;  // offset 0x0
    f32 lane;     // offset 0x4
};

// A car's race state (0x38), DeityCar's bytes 0x4-0x3B.
struct DState {
    int PlaceIndex(void) const { return place - 1; }  /* Helper name unproven: the place counted from 0 */
    u32 flags;   // offset 0x0
    s32 place;   // offset 0x4
    s32 score;   // offset 0x8, the overlay lists it when flags & 1
    f32 time;    // offset 0xC, the overlay lists it when flags & 2
    s32 lap;     // offset 0x10
    f32 lap_time;     // offset 0x14
    f32 best;    // offset 0x18
    f32 last;    // offset 0x1C
    f32 qual;    // offset 0x20
    s32 mode;    // offset 0x24
    u8 impaired; // offset 0x28
    f32 impairedTime;  // offset 0x2C
    DGridSlot grid;  // offset 0x30
};

// The car a DeityCar oversees (offsets only).
class DCar {
public:
    virtual void v08(void);
    virtual ~DCar(void);  // 0x0C (CarBody family: Init at 0x08, destructor at 0x0C)
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual void Teleport(void* info);  // 0x54
    virtual void Lap(void);             // 0x58
    u8 pad4[0x10 - 0x4];
    u32 type;  // offset 0x10
    u8 pad14[0x54 - 0x14];
    f32 fwd[3];  // offset 0x54
    u8 pad60[0x94 - 0x60];
    f32 pos[3];  // offset 0x94
    u8 padA0[0x1EC - 0xA0];
    s32 car_index;   // offset 0x1EC
    s32 car_type;    // offset 0x1F0
    u8 pad1F4[0x254 - 0x1F4];
    f32 qualTime;  // offset 0x254: the qualifying time (0 = none); name unproven
    u8 pad258[0x5BC - 0x258];
    f32 ahead;   // offset 0x5BC
    u8 pad5C0[0x5EC - 0x5C0];
    f32 boost;   // offset 0x5EC: catch-up
};

// The race director's per-car interface (CarBody::src, GetDeityCarByIndex), DeityCar's abstract base: its 0x40 table
// follows DeityCar's in .data (zero slots = pure virtuals). Its six default implementations are tiny inline stubs;
// the kept copies were emitted first by carbody (v14, IsImpaired, ClearImpaired), playcar (v28), aicar (v2C) and
// crushmaster (Impair), each right after its first virtual caller through a DeityBlob* (weak, first definition wins). The inline
// destructor's copy and the weak table come from DeityCar's constructor in deity.cpp. Class and member names unproven.
struct DeityBlob {
    virtual void Reset(void) = 0;             // 0x08
    virtual void Update(void) = 0;            // 0x0C
    virtual DState* State(void) = 0;          // 0x10
    virtual int v14(void) { return 0; }       // 0x14
    virtual IdealFollower* Ideal(void) = 0;   // 0x18
    virtual LineFollower* Line(void) = 0;     // 0x1C
    virtual DCar* Car(void) = 0;              // 0x20
    virtual void v24(void) = 0;               // 0x24
    virtual void v28(void* a, void* b, s32* out) {}  // 0x28
    virtual void v2C(void* a, void* b, s32* out) {}  // 0x2C
    virtual void Impair(int who) {}           // 0x30
    virtual void ClearImpaired(void) {}       // 0x34
    virtual int IsImpaired(void) { return 0; }  // 0x38
    virtual ~DeityBlob(void) {}               // 0x3C
};

class DeityCar : public DeityBlob {
public:
    DeityCar(void);
    virtual void Reset(void);             // 0x08
    virtual void Update(void);            // 0x0C
    virtual DState* State(void);          // 0x10
    virtual int v14(void);                // 0x14
    virtual IdealFollower* Ideal(void);   // 0x18
    virtual LineFollower* Line(void);     // 0x1C
    virtual DCar* Car(void);              // 0x20
    virtual void v24(void);               // 0x24
    virtual void v28(void* a, void* b, s32* out);  // 0x28
    virtual void v2C(void* a, void* b, s32* out);  // 0x2C
    virtual void Impair(int who);         // 0x30
    virtual void ClearImpaired(void);     // 0x34
    virtual int IsImpaired(void);         // 0x38 (a u8 flag; callers read r3 whole)
    virtual ~DeityCar(void);              // 0x3C
    virtual DState* State2(void);         // 0x40
    void SetRank(s32 r) {
        if (!locked) {
            rank = r;
        }
    }
    void CountCrossing(IdealPoint* from, IdealPoint* to);
    void SetQual(void);
    DState state;          // offset 0x4
    LineFollower* line;    // offset 0x3C
    ILPos ideal;           // offset 0x40
    ILPos racing;          // offset 0x4C
    IdealFollower* follower;  // offset 0x58
    DCar* car;             // offset 0x5C
    s32 index;             // offset 0x60
    s32 stuck;             // offset 0x64
    s32 finishLap;         // offset 0x68
    s32 start;             // offset 0x6C
    f32 finishTime;        // offset 0x70
    s32 rank;              // offset 0x74
    u8 locked;             // offset 0x78
    u8 finished;           // offset 0x79
    s32 ai;                // offset 0x7C
};

extern "C" DeityCar* GetDeityCar(int i);
extern "C" DeityCar* GetDeityCarByIndex(int i);

#ifdef __cplusplus
extern "C" {
#endif

s32 GetRacerCount(void);
f32 GetTimeToGreenFlag(void);
int GetCarIdByPlace(int place);
s32 GetCarStartSlot(int i);
int IsCarFinished(int i);
void AttachCarToLines(int i);
f32 CalculateRankDifference(int a, int b);
s32 GetTotalLaps(void);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

int InitializeDeitySnapshot(RaceStandings* snapshot);
void ResetLineFollowerPosition(int car_index);
void TeleportCarNearPlace(int car_index, s32 place);
void TeleportCarToTrack(int car_index);
void DeityEnterPostRace(void);
void DeityModeDraw(void);
int DeityModeKey(int );
void FillDeityStatus(StatePacket* status);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void FinishRaceState(void);
void FreeDeity(void);
f32 GetGreenFlagTime(void);
void InitDeity(EventDesc* race_desc);
void ProcessGreenFlagActivation(void);
void ProcessLapCrossings(void);
void ResetCarLineFollowers(int i, int reset, IdealPoint* start);
void ResetDeity(void);
void ResetDeityRace(void);
void StoreCenterLineLength(void);
void UpdateQualifyInfo(int i, s32 start, f32 qual);
#ifdef __cplusplus
}
#endif

#endif
