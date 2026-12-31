#ifndef GAME_IDEALLINE_H
#define GAME_IDEALLINE_H
// Race logic tracks progress along the centre line with IdealFollower.
// Computer drivers use CenterLine to sample the path ahead.

struct ILPos;

#include "game/common.h"
#include "game/v2.h"
#include "game/centerline.h"
#include "game/ilpos.h"

// Track ideal/centre-line followers (idealline.cpp; used by deity, AI drivers, and race modes).

// The developers' name: the game's message says "CenterLine::convert_meters_to_ilpos" (idealline.cpp).
class CenterLine {
public:
    CenterLine(void);
    virtual ~CenterLine(void);
    virtual int SetLine(IdealLineRes* centerline);
    // If SetLine returns 1, sets the position from pos and dir with no starting segment.
    virtual void Attach(IdealLineRes* line, V2* pos, V2* dir) {
        if (SetLine(line) == 1) {
            SetPosition(pos, dir, 0);
        }
    }

    IdealLineRes* GetLine(void) const { return line; }
    void Clear(void);
    void Init(void);
    int Update(V2* position);
    void SetPosition(V2* position, V2* input_dir, IdealPoint* start);
    void Locate(V2* position, V2* input_dir, ILPos* out, int unused) const;
    f32 Project(IdealPoint* segment, f32 t, const V2* position);
    int Step(const V2* position);
    int TryLocate(const V2* position, IdealPoint** seg, f32* t) const;
    ILPos GetILPosAtDistance(f32 distance) const;
    void SampleAhead(f32 distance, V2* outPos, V2* outDir, f32* outSpeed, ILPos* outIl);
    u32 GetAbsoluteIlpos(const ILPos* position);
    ILPos DecodePackedPosition(u32 packed_position) const;
    ILPos convert_meters_to_ilpos(f32 distance);
    int IsMovingBackward(ValVec3* velocity, f32 threshold);

    ILPos il;      // offset 0x4: the current position on the line (segment and fraction)
    V2 dir;        // offset 0x10: unit direction of the line at il
    V2 off;        // offset 0x18: from the line point at il to the followed position
    V2 pos;        // offset 0x20: the line point at il
    u8 wide;       // offset 0x28: set when the position is more than 15 ft plus half the width off the line
    IdealLineRes* line;  // offset 0x2C: the line being followed
    // Unread pointer from the racing line to the same car's center follower. Each line is updated separately.
    CenterLine* link;    // offset 0x30
};

// IdealFollower's optional segment times. The follower requests two extra entries when it allocates the array.
struct TimeArray {
    // Starts with no timing buffer, a segment count of zero and zero capacity.
    TimeArray(void) {
        cap = 0;
        n = 0;
        data = 0;
    }
    // Deletes the time array's storage if present and clears the data pointer.
    ~TimeArray(void) {
        if (data) {
            delete[] data;
        }
        data = 0;
    }
    void Init(s32 count, s32 extra);

    // When the car last passed each segment (far future after a reset); deity followers keep it, car gaps read it.
    f32* data;  // offset 0x0
    // Wrap count for line timing, excluding spare slots. Setting a line successfully takes total >> 16 if data exists.
    s32 n;      // offset 0x4
    // Unread allocation length includes two spare times. Changing lines updates the wrap count without resizing.
    s32 cap;    // offset 0x8
};

// CenterLine subclass owned by DeityCar. Tracks progress, lateral motion,
// speed and timing along the ideal line.
class IdealFollower : public CenterLine {
public:
    IdealFollower(int withTimes, IdealLineRes* centerline);
    // No user destructor: the implicit one is what the game has.
    virtual int SetLine(IdealLineRes* centerline);
    // If SetLine returns 1, starts at pos and dir with resetTimes set and no starting segment.
    virtual void Attach(IdealLineRes* line, V2* pos, V2* dir) {
        if (SetLine(line) == 1) {
            Start(pos, dir, 1, 0);
        }
    }

    void Reset(void);
    void Start(V2* position, V2* input_dir, int resetTimes, IdealPoint* start);
    void ClearFlag(void);
    int Track(V2* position, f32* progress);
    void UpdatePerp(void);

    // Counts x from base, wrapping at the line total. Nothing sets base above 0, so x comes back unchanged.
    u32 Rel(u32 x) const {
        u32 b = base;
        if (b) {
            return (x - b + line->total) % line->total;
        }
        return x;
    }

    u32 base;       // offset 0x34: ilpos that Rel() counts from (0 = absolute)
    // Perpendicular (dir.y, -dir.x). ConsiderFollowTarget dots it with the XZ components of the car's world Z axis.
    V2 perp;        // offset 0x38
    f32 lateral;    // offset 0x40: signed sideways offset from the line
    f32 latSpeed;   // offset 0x44: smoothed sideways speed (per second)
    f32 travel;     // offset 0x48: distance along the line (segment dist plus fraction of its length)
    f32 speed;      // offset 0x4C: change of travel per second, corrected for the lap wrap
    TimeArray times;  // offset 0x50: per-segment time stamp of the last pass, for CalculateTimeDifference
    IdealPoint* last;  // offset 0x5C: segment at the end of the previous Track
    IdealPoint* prev;  // offset 0x60: segment Track ended on (the next Track compares it to see if il.seg moved)
    // Start and car reset clear this byte. Nothing sets it, so rank uses absolute line position instead of car index.
    u8 flag;        // offset 0x64
};

// idealline.cpp's functions, as it defines them.

ILPos LocateOnRacingLine(CenterLine* follower, V2* position);
f32 CalculateTimeDifference(const IdealFollower* follower, const IdealFollower* other_follower);
f32 GetCenterLineLength(void);
void BeginRacingLines(void);
void EndRacingLines(void);
// The follower the game keeps on the centre line for lookups (phystask.cpp).
IdealFollower* GetUtilCenterline(void);
IdealPoint* FindClosestIdealPoint(V2* position, V2* d, IdealLineRes* line);

#endif
