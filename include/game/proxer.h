#ifndef GAME_PROXER_H
#define GAME_PROXER_H
// Car proximity tracker (proxer.cpp): per-car records and closeness-sorted car pairs for AI.
#include "game/common.h"
#include "game/v2.h"

struct NearCar;

// Proxer's record for two cars. Stores their IDs, relative position and
// velocity, squared distance and per-car flags for proximity checks.
struct Pair {
    // Marks both car IDs as -1 and clears the relative position, relative velocity and close flag.
    Pair(void) {
        b = -1;
        dvel.y = 0.0f;
        dvel.x = 0.0f;
        dpos.y = 0.0f;
        dpos.x = 0.0f;
        a = -1;
        close = 0;
    }
    void UpdateDist(void);
    void GetRelativePos(int car, V2* out);
    void GetRelativeVelocity(int car, V2* out);
    void SetPos(const struct CarRec* a, const struct CarRec* b);

    // Overlap with |dy| below two league car lengths after any lap correction. Close pairs skip the time estimate.
    u8 close;    // offset 0x0
    // Process sets 123. Only non-close pairs sharing a section bit can get a closing time or the fallback 8.
    f32 time;    // offset 0x4
    // Priority for car a in Compare. A shared section is required. Close pairs flag both cars, otherwise direction
    // matters.
    u8 aFlag;    // offset 0x8
    // Lower car index after setup, or -1 before setup. This car uses aFlag and its partner is b.
    s32 a;       // offset 0xC
    // Priority for car b in Compare. A shared section is required. Close pairs flag both cars, otherwise direction
    // matters.
    u8 bFlag;    // offset 0x10
    // Higher car index in the pair. Viewing from this car reverses relative position and velocity unless it is flipped.
    s32 b;       // offset 0x14
    // Squared planar separation. Only the unused debug chase tests for less than 2500, and flag 0x20 is never set.
    f32 dist2;   // offset 0x18
    // B minus A in track space (x across the line, y along the lap; y wraps to under half a lap unless section mask 8).
    V2 dpos;     // offset 0x1C
    // Velocity of B minus A. The relative velocity query reverses it when exactly one of car == b and flipped is true.
    V2 dvel;     // offset 0x24
};

// Proxer's position, velocity and pair pointers for one car.
struct CarRec {
    // Track-space position from the ideal line: x across it, y along the lap; zeroed while the car is inactive.
    V2 pos;       // offset 0x0
    // Line-relative velocity: x the follower's lateral speed, y its speed along the line.
    V2 vel;       // offset 0x8
    // Smoothed change in signed forward speed per second. Activate zeros it. Only the next smoothing step reads it.
    f32 accel;    // offset 0x10
    // Would reverse the pair's sign convention and forward speed. Update clears it before processing each active car.
    u8 flipped;   // offset 0x14
    // Starts on. When off, Update clears position, velocity and section but leaves the other car data alone.
    u8 active;    // offset 0x15
    // Section mask for pair timing. Any shared bit qualifies. Mask 8 on either car prevents wrapping the lap distance.
    u8 sec;       // offset 0x16
    Pair* table[1];  // offset 0x18 ([3][count])

    // Zeros both velocity components without changing the car's position or acceleration.
    void ClearVel(void) {
        vel.x = 0.0f;
        vel.y = 0.0f;
    }
};

class Proxer;
typedef int (Proxer::*PairCmp)(Pair* a, Pair* b);

// Car proximity tracker installed by CreateProxer. Owns the per-car records
// and pair array used to sort nearby cars for the AI.
class Proxer {
public:
    Proxer(s32 n);
    ~Proxer(void);
    void Build(void);
    void Activate(int i);
    void Update(int i);
    void SetActive(int i, u8 on);
    void SortCar(int i);
    void UpdateAll(void);
    void Process(void);
    int Compare(Pair* pair, Pair* other_pair);
    void Sort(Pair** list, PairCmp cmp, int k);

    // Locates a car record by advancing i byte strides through recs before casting the result to CarRec.
    CarRec* Rec(int i) { return (CarRec*)(recs + i * stride); }

    // Cars tracked, n from the constructor.
    s32 count;    // offset 0x0
    // Car being sorted. Compare uses that car's flag in each pair and puts flagged pairs first.
    s32 key;      // offset 0x4
    // One Pair per pair of cars, n(n-1)/2 of them (at least 1); Build points each car's table at its pairs.
    Pair* pairs;  // offset 0x8
    // Bytes per car record include three pointer slots per car. Rec uses the same spacing as the allocation.
    s32 stride;   // offset 0xC
    // One record per car at intervals of stride bytes. Each record has room for three pair pointers per car.
    u8* recs;     // offset 0x10
    // Center line length for reversing travel and wrapping gaps over half a lap unless either section has flag 8.
    f32 lapLen;   // offset 0x14
};

f32 GetPredictedLineX(const NearCar* nearby_car);
void CreateProxer(s32 n);
void DestroyProxer(void);
void BuildProxer(void);

extern Proxer* gProxerPtr;
extern Proxer* gProxer;

#endif
