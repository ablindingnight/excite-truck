#ifndef GAME_DEITY_H
#define GAME_DEITY_H
// The race director's per-car record (deity.cpp's DeityCar): race state (DState, via State()),
// ideal/racing line positions, followers, and car pointer.
#include "game/common.h"
#include "game/centerline.h"
#include "game/ilpos.h"
#include "game/rigid.h"

struct EventDesc;

struct RaceStandings;
struct StatePacket;
struct CarPlace;

class CenterLine;
class IdealFollower;
class CarBody;

// Grid slot: the car in front in the same column and the column offset.
struct DGridSlot {
    // Previous car in the same starting column, null at its head. AI adjusts grid speed using the distance to that car.
    CarBody* ahead;  // offset 0x0
    // Starting offset across the line. Positive selects the right side for line assignment. A solo start uses zero.
    f32 lane;     // offset 0x4
};

// A car's race state (0x38), DeityCar's bytes 0x4-0x3B.
struct DState {
    // Subtracts one for the standings index. First place maps to zero and an unset place of zero gives -1.
    int PlaceIndex(void) const { return place - 1; }  /* The place counted from 0 */
    // Only 4 is ever set: wrong way (DeityCar::UpdateStuck). Nothing sets 1 or 2, so score and time never show.
    u32 flags;   // offset 0x0
    // One-based race order. Reset uses the starting position and the sort writes each car's new place.
    s32 place;   // offset 0x4
    s32 score;   // offset 0x8, the overlay lists it when flags & 1 (never set, so never shown)
    f32 time;    // offset 0xC, the overlay lists it when flags & 2 (never set, so never shown)
    // The finish test uses total laps plus one. A backward crossing can reduce lap but never below zero.
    s32 lap;     // offset 0x10
    // Physics time since finishTime. Used for the five-second lap panel test. IsTimedLap always returns zero.
    f32 lap_time;     // offset 0x14
    // Best lap time. A crossing with a lap time replaces a value at or below 0.1, otherwise it keeps the faster time.
    f32 best;    // offset 0x18
    // Duration of the last timed lap, even if it did not improve best.
    f32 last;    // offset 0x1C
    // Qualifying value for start order. The comparison treats values below 1 as 100000 without changing this field.
    f32 qual;    // offset 0x20
    // Reset sets 1 on the grid. Ending the green-flag wait sets 0 and finishing sets 3.
    s32 mode;    // offset 0x24
    // Impair sets this and ClearImpaired resets it. While set, StillRacing returns false and player controls lock.
    u8 impaired; // offset 0x28
    // Impair saves physics time and ClearImpaired writes -1. The packet copies this value but no timer uses it.
    f32 impairedTime;  // offset 0x2C
    // Start grid slot from ResetDeityRace: 1st, 3rd... left column, 2nd, 4th... right (solo: centre); the car ahead.
    DGridSlot grid;  // offset 0x30
};

// The race director's per-car interface (CarBody::src, GetDeityCarByIndex), DeityCar's abstract base: its 0x40 table
// follows DeityCar's in .data (zero slots = pure virtuals). Its six default implementations are tiny inline stubs.
struct DeityBlob {
    virtual void Reset(void) = 0;             // 0x08
    virtual void Update(void) = 0;            // 0x0C
    virtual DState* State(void) = 0;          // 0x10
    // Unused default returning zero for the self-right test. Every race proxy is a DeityCar and returns one.
    virtual int v14(void) { return 0; }       // 0x14
    virtual IdealFollower* Ideal(void) = 0;   // 0x18
    virtual CenterLine* Line(void) = 0;       // 0x1C
    virtual CarBody* Car(void) = 0;              // 0x20
    virtual void v24(void) = 0;               // 0x24
    // Unused default that leaves position, speed and flags alone. Race proxies use DeityCar::GetDriveTarget.
    virtual void GetDriveTarget(V2* pos, f32* speed, u32* flags) {}  // 0x28
    // Unused default that leaves all grid outputs alone. DeityCar clears flags before testing for an AI manager.
    virtual void GetGridTarget(V2* pos, f32* speed, u32* flags) {}  // 0x2C
    // Unused default that ignores who caused the impairment. Race proxies use DeityCar to set the flag and time.
    virtual void Impair(int who) {}           // 0x30
    // Unused default that clears nothing. DeityCar clears the impaired flag and sets the time to -1.
    virtual void ClearImpaired(void) {}       // 0x34
    // Unused default returning zero. Every race proxy uses DeityCar's impaired flag instead.
    virtual int IsImpaired(void) { return 0; }  // 0x38
    // Adds no cleanup after DeityCar releases its follower and line.
    virtual ~DeityBlob(void) {}               // 0x3C
};

// One entry in the race's gDeityProxyList. Links a car body to its race state,
// line followers, lap and finish information and rank.
class DeityCar : public DeityBlob {
public:
    DeityCar(void);
    virtual void Reset(void);             // 0x08
    virtual void Update(void);            // 0x0C
    virtual DState* State(void);          // 0x10
    virtual int v14(void);                // 0x14
    virtual IdealFollower* Ideal(void);   // 0x18
    virtual CenterLine* Line(void);       // 0x1C
    virtual CarBody* Car(void);              // 0x20
    virtual void v24(void);               // 0x24
    virtual void GetDriveTarget(V2* pos, f32* speed, u32* flags);  // 0x28
    virtual void GetGridTarget(V2* pos, f32* speed, u32* flags);  // 0x2C
    virtual void Impair(int who);         // 0x30
    virtual void ClearImpaired(void);     // 0x34
    virtual int IsImpaired(void);         // 0x38 (a u8 flag)
    virtual ~DeityCar(void);              // 0x3C
    virtual DState* State2(void);         // 0x40
    // Writes the race rank unless the finish order is locked. The last player to finish locks it for every car.
    void SetRank(s32 r) {
        if (!locked) {
            rank = r;
        }
    }
    void CountCrossing(IdealPoint* from, IdealPoint* to);
    void SetQual(void);
    void Teleport(CarPlace* t);
    void UpdateStuck(void);
    void RecordLapCrossing(f32 t);
    void Initialize(int car_index, CarBody* body);
    void ResetCenterLines(int reset, IdealPoint* start_point);
    void AttachToLines(void);
    void UpdatePathData(void);
    // The car's race state (DState): place, lap, flags and impairment among it; State() and State2() return it.
    DState state;          // offset 0x4
    // Racing line linked to the separate center-line follower. Initialize selects the racing line for this car.
    CenterLine* line;      // offset 0x3C
    // Snapshot of the ideal follower's segment, fraction and mode. ResetCenterLinePosition uses the segment's ilpos.
    ILPos ideal;           // offset 0x40
    // Copy of the racing line's position (line->il) from attach, reset and updates; non-player teleports start from it.
    ILPos racing;          // offset 0x4C
    // Initialize creates this center-line follower and assigns it to line->link. The DeityCar destructor deletes it.
    IdealFollower* follower;  // offset 0x58
    // The car this follows (Initialize); 0 before.
    CarBody* car;             // offset 0x5C
    // The car's number (Initialize); -1 before.
    s32 index;             // offset 0x60
    // Counts consecutive updates with velocity along the line below -16/3.6. At 30, sets mask 4 in the race state.
    s32 stuck;             // offset 0x64
    // Expected lap at the crossing. A match advances it with state.lap. Sorting treats total laps plus one as done.
    s32 finishLap;         // offset 0x68
    // Zero-based starting slot, initially -1. The initial place is one greater than this slot.
    s32 start;             // offset 0x6C
    // Time of the last counted lap after lap zero. The next lap uses it as its start time. Reset sets zero.
    f32 finishTime;        // offset 0x70
    // Higher values sort first among unfinished cars on the same lap. Queued crossings can override line position.
    s32 rank;              // offset 0x74
    // Once all player cars finish, every car ignores further lap crossings and rank changes through SetRank.
    u8 locked;             // offset 0x78
    // Set when this car reaches lap gTotalLaps + 1. Blocks further lap crossings even before the finish order locks.
    u8 finished;           // offset 0x79
    // Reset sets zero. Task managers ignore it for targets, lap checks and fallback respawn, which passes car 0's ai.
    s32 ai;                // offset 0x7C
};

void TeleportCarToTrack(int car_index);
void TeleportCarNearPlace(int car_index, s32 place);
void InitDeity(EventDesc* race_desc);
void FreeDeity(void);
void StoreCenterLineLength(void);
void FinishRaceState(void);
void ProcessGreenFlagActivation(void);
void ProcessLapCrossings(void);
void ResetDeity(void);
void ResetDeityRace(void);
void DeityEnterPostRace(void);
int InitializeDeitySnapshot(RaceStandings* snapshot);
void FillDeityStatus(StatePacket* status);
DeityCar* GetDeityCarByIndex(int i);
DeityCar* GetDeityCar(int i);
s32 GetTotalLaps(void);
s32 GetRacerCount(void);
int IsCarFinished(int i);
int GetCarIdByPlace(int place);
f32 CalculateRankDifference(int a, int b);
s32 GetCarStartSlot(int i);
f32 GetGreenFlagTime(void);
f32 GetTimeToGreenFlag(void);
void ResetCarCenterLines(int i, int reset, IdealPoint* start);
void AttachCarToLines(int i);
void ResetCenterLinePosition(int car_index);
void UpdateQualifyInfo(int i, s32 start, f32 qual);
int DeityModeKey(int );
void DeityModeDraw(void);
u32 GetDeityCarLap(int car);
DeityCar* InitDeityCarSlot(int car_index, CarBody* car);
void NotifyDeityCarContact(CarBody* a, CarBody* b, const RVec3* point, const RVec3* vector);

#endif
