#ifndef GAME_IDEALLINE_H
#define GAME_IDEALLINE_H

struct ILPos;

#include "game/common.h"
#include "game/v2.h"
#include "game/centerline.h"
#include "game/ilpos.h"

// The track's ideal/centre line and its followers (idealline.cpp), shared by its users (port: one definition of each
// class). Moved verbatim from idealline.cpp, ObstaclesVtable 2026-11-16.

class LineFollower {
public:
    LineFollower(void);
    virtual ~LineFollower(void);
    virtual int SetLine(CenterLine* centerline);
    virtual void Attach(CenterLine* line, V2* pos, V2* dir) {
        if (SetLine(line) == 1) {
            SetPosition(pos, dir, 0);
        }
    }

    CenterLine* GetLine(void) const { return line; }  // name unproven
    void Clear(void);
    void Init(void);
    int Update(V2* position);
    void SetPosition(V2* position, V2* input_dir, IdealPoint* start);
    void Locate(V2* position, V2* input_dir, ILPos* out, int unused) const;
    f32 Project(IdealPoint* segment, f32 t, V2* position);
    int Step(V2* position);

    ILPos il;      // offset 0x4
    V2 dir;        // offset 0x10
    V2 off;        // offset 0x18
    V2 pos;        // offset 0x20
    u8 wide;       // offset 0x28
    CenterLine* line;  // offset 0x2C
    LineFollower* link;  // offset 0x30
};

struct TimeArray {
    TimeArray(void) {
        cap = 0;
        n = 0;
        data = 0;
    }
    ~TimeArray(void) {
        if (data) {
            delete[] data;
        }
        data = 0;
    }
    void Init(s32 count, s32 extra);

    f32* data;  // offset 0x0
    s32 n;      // offset 0x4
    s32 cap;    // offset 0x8
};

class IdealFollower : public LineFollower {
public:
    IdealFollower(int withTimes, CenterLine* centerline);
    // No user destructor: retail's is implicit (no vptr store where it is inlined; emitted before the in-class
    // Attach pair at the end of idealline.cpp). Aids audit 2, 2026-11-17.
    virtual int SetLine(CenterLine* centerline);
    virtual void Attach(CenterLine* line, V2* pos, V2* dir) {
        if (SetLine(line) == 1) {
            Start(pos, dir, 1, 0);
        }
    }

    void Reset(void);
    void Start(V2* position, V2* input_dir, int resetTimes, IdealPoint* start);
    void ClearFlag(void);
    int Track(V2* position, f32* progress);
    void UpdatePerp(void);

    u32 Rel(u32 x) const {
        u32 b = base;
        if (b) {
            return (x - b + line->total) % line->total;
        }
        return x;
    }

    u32 base;       // offset 0x34
    V2 perp;        // offset 0x38
    f32 lateral;    // offset 0x40
    f32 latSpeed;   // offset 0x44
    f32 travel;     // offset 0x48
    f32 speed;      // offset 0x4C
    TimeArray times;  // offset 0x50
    IdealPoint* last;  // offset 0x5C
    IdealPoint* prev;  // offset 0x60
    u8 flag;        // offset 0x64
};

// The follower the game keeps on the centre line for lookups (phystask.cpp).
extern "C" IdealFollower* GetUtilCenterline(void);

// idealline.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

int IsMovingBackward(LineFollower* follower, ValVec3* velocity, f32 threshold);
f32 GetCenterLineLength(void);
ILPos LocateOnRacingLine(LineFollower* follower, V2* position);
ILPos DecodePackedLinePosition(const LineFollower* follower, u32 packed_position);
ILPos convert_meters_to_ilpos(LineFollower* follower, f32 distance);

void SampleIdealLineAhead(LineFollower* follower, f32 distance, V2* outPos, V2* outDir, f32* outSpeed, ILPos* outIl);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
u32 GetAbsoluteIlpos(LineFollower* follower, const ILPos* position);
void BeginRacingLines(void);
f32 CalculateTimeDifference(const IdealFollower* follower, const IdealFollower* other_follower);
void EndRacingLines(void);
ILPos GetILPosAtDistance(const LineFollower* follower, f32 distance);
#ifdef __cplusplus
}
#endif

#endif
