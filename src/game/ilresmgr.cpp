// The centre line tracks race progress. A second follower follows the racing line picked here for each car.
// The world loads one centre line (<line_basename>track.ild). Racing lines try .ili, then ghostcar.res .il0.
// Success maps that line onto the centre line. If both lookups fail, the loader requests the centre file again.
// Excite Race, Versus, Tutorial and Challenge's Ring use racingline_set. Gate and Crush share one racing line
// among all cars. Gate names it with ghostline_basename and Crush uses line_basename.
// Reset gives slot i line i modulo the set size. After grid setup, explicit left or right tags can replace that
// pick. Untagged lines do not match either side. While time to the green flag message is positive, LineFor
// returns car 0's pick even when it updates another car's choice.
// A set schedules a random check 2000 to 4000 seconds ahead. A due check can pick the same line again.
// Unused: restricting these checks to legal_transition_regions. The sets leave that list empty.
// Unused: pace control (Orbit) would ask for another line only when a computer truck was over 99,999 m further
// ahead of the player than its target gap. No course allows that. A repeat pick would step to the next line and wrap.
// A player truck gets the set line whose point is nearest to it when its computer driver is set up or reset and
// when it is put back on the track, comparing one point per line from above. That pick, like a switch, restarts
// the truck's check timer. World shutdown frees both line sources.
// Talks to: world, idealline, idealres, deity, orbit, aicar, random.
#include "game/racesetup.h"
#include "game/arenabnd.h"
#include "game/world.h"

struct RaceSetup;
#include "game/bound.h"
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/ilresmgr.h"
#include "game/idealres.h"
#include "game/mathutil.h"
#include "game/res.h"
#include "game/random.h"
#include "game/mem.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/deity.h"
#include "game/centerline.h"
#include "game/pathset.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/carbody.h"
#include "game/strcat.h"
#include "game/idealline.h"

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))


struct IdealLineRes;
struct Bound;

// Truncates the string at its last dot, leaving a string with no dot unchanged.
void RemoveFileExtension(char* filename) {
    char* extension = strrchr(filename, '.');
    if (extension) {
        *extension = 0;
    }
}

// Gets the current world event node for the center filename, single racing line and line set selection.
ValueNode* GetLineEventNode(void) { return GetEvent(GetWorldRaceOpts()->event)->node; }

// Appends track.ild to the event's line_basename in the supplied buffer and returns that buffer.
char* BuildTrackFilename(char* buf, int size) {
    const char* base = GetLineEventNode()->GetString("line_basename", "");
    SafeSprintf(buf, size, "%strack.ild", base);
    return buf;
}

// Writes a racing line resource name into buf and returns buf: "<name>.ili" (the track's name when name is empty), or
// with ghost "*ghostcar.res/<name>_<track>.il0" (no "_" for an empty name). LoadRacingLine calls it.
char* BuildGhostCarResourcePath(char* buf, int size, const char* name, int ghost) {
    char track[0x20];
    SafeStrCopy(track, GetWorldRaceSetup()->track, sizeof(track));
    RemoveFileExtension(track);
    if (ghost) {
        SafeSprintf(buf, size, "*ghostcar.res/%s%s%s.il0", name, *name ? "_" : "", track);
    } else {
        SafeSprintf(buf, size, "%s.ili", *name ? name : track);
    }
    return buf;
}

// One source of lines (centre line, one racing line or a set of them).
class LineSource {
public:
    // Empty base destructor. Each derived source releases its own line resources.
    virtual ~LineSource(void) {}                           // 0x08
    virtual IdealLineRes* GetLine(int i) = 0;              // 0x0C
    virtual IdealLineRes* Get(int car) = 0;                // 0x10
    virtual void Reset(void) = 0;                          // 0x14
    // SingleLine inherits this no-op when a car attaches. Only LineSet searches for a nearby racing line.
    virtual void Snap(int car, const f32* pos) {}          // 0x18
    // SingleLine inherits this empty slot. Orbit skips Crush and needs a non-player role to request a switch.
    virtual void Switch(int car) {}                        // 0x1C
    // SingleLine ignores grid lane assignments. LineSet overrides this to select by side.
    virtual void Assign(void) {}                           // 0x20
};

IdealLineRes* LoadRacingLine(const char* name, LineSource* center);

namespace {
class CenterSource : public LineSource {
public:
    CenterSource(void);
    // Releases the shared center line when the path set deletes its center source.
    virtual ~CenterSource(void) { FreeIdealLineResources(&line); }
    // Gives every car the same center resource, regardless of its racing line assignment.
    virtual IdealLineRes* Get(int car) { return line; }
    // Ignores the line index and returns the sole center resource, including for racing line remapping.
    virtual IdealLineRes* GetLine(int i) { return line; }
    // Keeps the center line unchanged when the path set resets. It has no per-car picks or timers.
    virtual void Reset(void) {}

    // The track's center line (BuildTrackFilename); failing to load it panics.
    IdealLineRes* line;  // offset 0x4
};

class SingleLine : public LineSource {
public:
    SingleLine(LineSource* center);
    // Releases the single racing resource, including a center line loaded as the fallback.
    virtual ~SingleLine(void) { FreeIdealLineResources(&line); }
    // Returns the one racing line for every car, with no per-car choice or timer.
    virtual IdealLineRes* Get(int car) { return line; }
    // Returns the single racing line for index zero and null for any other index.
    virtual IdealLineRes* GetLine(int i) {
        if (i == 0) {
            return line;
        }
        return 0;
    }
    // Keeps the single racing resource on reset. Only a line set needs to rebuild the car assignments.
    virtual void Reset(void) {}

    // The "ghostline_basename" or "line_basename" line, for every car.
    IdealLineRes* line;  // offset 0x4
};

enum LineSide { kLeft, kRight, kEither };

struct LineEntry {
    IdealLineRes* line;  // offset 0x0
    s32 side;            // offset 0x4 (0 left, 1 right, 2 either)
};

struct CarLine {
    f32 next;            // offset 0x0 (race time of the next change)
    IdealLineRes* line;  // offset 0x4
};

class LineSet : public LineSource {
public:
    // Name reconstructed.
    void FreeLines(void) {
        for (int i = 0; i < lines.count; i++) {
            FreeIdealLineResources(&lines[i].line);
        }
        lines.count = 0;
    }
    LineSet(ValueNode* set, LineSource* center);
    // The RacingLines destructor frees the lines and region blocks here and clears both counts.
    virtual ~LineSet(void) {
        FreeLines();
        for (int i = 0; i < regions.count; i++) {
            MemFreeType1(regions[i]);
        }
        regions.count = 0;
    }
    // Returns lines[i].line for i below the count and null at or above it. The caller must supply a nonnegative index.
    virtual IdealLineRes* GetLine(int i) {
        if (i < lines.count) {
            return lines[i].line;
        }
        return 0;
    }
    // A random line, or the one after it when that is `skip`.
    // Get skips an empty slot, Switch the current line.
    IdealLineRes* PickLine(IdealLineRes* skip) {
        int k = RandomIntInRange(4, 0, lines.count);
        IdealLineRes* l = lines.At(k)->line;
        if (l == skip) {
            l = lines.At((k + 1) % lines.count)->line;
        }
        return l;
    }
    // When due, pick again, possibly the same line. Unused: delaying a check by one second outside the regions.
    // A positive time to the green flag message makes the caller see car 0's line.
    virtual IdealLineRes* Get(int car) {
        CarLine* c = &cars[car];
        f32 now = gPhysicsTime;
        if (now >= c->next) {
            if (InRegion(GetRaceCarRec(car))) {
                IdealLineRes* l = PickLine(0);
                StoreLine(car, l, now);
            } else {
                c->next += 1.0f;
            }
        }
        return GetTimeToGreenFlag() > 0.0f ? cars[0].line : cars[car].line;
    }
    virtual void Reset(void);
    // Stores the car's line and schedules its next check at now plus a random interval from minT to maxT.
    inline void StoreLine(int car, IdealLineRes* line, f32 now) {
        cars[car].next = now + GetRandomFloatInRange(4, minT, maxT);
        cars[car].line = line;
    }
    // Picks a line, stepping to the next slot on a repeat, and schedules the car's next switch from physics time.
    virtual void Switch(int car) {
        f32 now = gPhysicsTime;
        IdealLineRes* l = PickLine(cars[car].line);
        StoreLine(car, l, now);
    }
    // Choose the line whose nearest point is closest in XZ and renew the car's deadline from physics time.
    virtual void Snap(int car, const f32* pos) {
        V2 p;
        f32 best;
        int bi;
        int i;
        p.x = pos[0];
        p.y = pos[2];
        best = 2.5e7f;
        bi = -1;
        for (i = 0; i < lines.count; i++) {
            IdealPoint* q = FindClosestIdealPoint(&p, 0, lines[i].line);
            V2C d(p.x - q->pos.x, p.y - q->pos.y);
            f32 dd = Len2(d.x, d.y);
            if (dd < best) {
                bi = i;
                best = dd;
            }
        }
        StoreLine(car, lines[bi].line, gPhysicsTime);
    }
    // LineSet collects up to eight ideal lines on each racer's starting side.
    // If any match, the racer index modulo the match count selects the line.
    virtual void Assign(void) {
        int n;
        f32 now;
        LineEntry* e;
        IdealLineRes* l;
        n = GetRacerCount();
        now = gPhysicsTime;
        int i;
        for (i = 0; i < n; i++) {
            FixedSimpleArray<IdealLineRes*, 8> cand;
            LineSide right;
            if (GetDeityCar(i)->State()->grid.lane > 0.0f) {
                right = kRight;
            } else {
                right = kLeft;
            }
            int j;
            for (j = 0; j < lines.count && cand.HasRoom(); j++) {
                e = &lines.data[j];
                if (right == e->side) {
                    cand.Push(e->line);
                }
            }
            if (cand.count > 0) {
                l = cand[i % cand.count];
                StoreLine(i, l, now);
            }
        }
    }

    // The empty list allows a pick anywhere. Unused: testing the car's XZ position against region boundaries.
    int InRegion(CarBody* race_car) {
        int i;
        for (i = 0; i < regions.count; i++) {
            f32 x = race_car->mtx.pos.x;
            f32 z = race_car->mtx.pos.z;
            if (IsPointInBound(regions[i], x, z)) {
                return 1;
            }
        }
        return regions.count == 0;
    }

    // The racing line set's line1, line2, ...
    FixedSimpleArray<LineEntry, 16> lines;  // offset 0x4
    // Unused: no set supplies legal_transition_regions. Only the timer check asks about them.
    FixedSimpleArray<Bound*, 16> regions;  // offset 0x90
    // Seconds until the next automatic check. The tables override 15 and 60 with 2000 and 4000.
    f32 minT;                        // offset 0xDC
    f32 maxT;                        // offset 0xE0
    // Each car's line and the physics time of its next check.
    CarLine cars[kRaceCarSlots];                 // offset 0xE4
};
}  // namespace

// The manager behind GetRacingLines: forwards to the centre line and the racing line source.
class RacingLines : public PathSet {
public:
    // Stores both sources. All cars share the center line. Only a LineSet can supply different racing lines.
    RacingLines(LineSource* racing_source, LineSource* center_source) {
        center = center_source;
        racing = racing_source;
    }
    // Deletes the center line source first and the racing line source second.
    virtual ~RacingLines(void) {
        delete center;
        delete racing;
    }
    // Routes indexed center queries to the center source. Its one line serves every index.
    virtual IdealLineRes* GetLine(int i) { return center->GetLine(i); }
    // Looks up a racing line by index. A null result ends the map and object loops.
    virtual IdealLineRes* GetRacingLine(int i) { return racing->GetLine(i); }
    // Asks the center source for the car's line. All car followers share that resource.
    virtual IdealLineRes* CenterFor(int car) { return center->Get(car); }
    // Returns the shared line or the car's pick. A set answers with car zero's pick until the "green flag!" message.
    virtual IdealLineRes* LineFor(int car) { return racing->Get(car); }
    // Resets center before racing. Only LineSet does work, reassigning each car's line and next check time.
    virtual void Reset(void) {
        center->Reset();
        racing->Reset();
    }
    // Forwards the car and position to the racing source. Only a line set picks a line by XZ distance.
    virtual void Snap(int car, const f32* pos) { racing->Snap(car, pos); }
    // Drops Orbit's on argument. A line set renews the car's timer even when it has just one line to choose from.
    virtual void Switch(int car, int on) { racing->Switch(car); }
    // Requests grid assignments from the racing source. A line set keeps the old pick if no side matches.
    virtual void Assign(void) { racing->Assign(); }

    LineSource* racing;  // offset 0x4
    LineSource* center;  // offset 0x8
};

static PathSet* gRacingLinesPtr;

// Loads the racing line called name (its .ili file, else from ghostcar.res) and maps it onto center's line; if neither
// loads it loads the event's centre line file instead, unmapped. The SingleLine and LineSet constructors call it.
IdealLineRes* LoadRacingLine(const char* name, LineSource* center) {
    char buf[0x40];
    BuildGhostCarResourcePath(buf, sizeof(buf), name, 0);
    IdealLineRes* r = LoadIdealLineResource(buf);
    if (!r) {
        DebugPrint("ilresmgr: Can't load racingline \"%s\", using ghostcar.res", buf);
        BuildGhostCarResourcePath(buf, sizeof(buf), name, 1);
        r = LoadIdealLineResource(buf);
    }
    if (!r) {
        DebugPrint("ilresmgr: Can't load racingline \"%s\", using centerline", buf);
        r = LoadIdealLineResource(BuildTrackFilename(buf, sizeof(buf)));
    } else {
        MapRacingLineToCenterLine(r, center->GetLine(0));
    }
    return r;
}

// LoadRacingLines loads the centre line here and calls GamePanic with the filename on failure.
inline CenterSource::CenterSource(void) {
    char buf[0x40];
    line = LoadIdealLineResource(BuildTrackFilename(buf, sizeof(buf)));
    if (!line) {
        GamePanic("ilresmgr: Can't load \"%s\"", buf);
    }
}

// Uses ghostline_basename or line_basename. Tries the .ili, then ghostcar.res, then the center line file.
inline SingleLine::SingleLine(LineSource* center) {
    ValueNode* node = GetLineEventNode();
    line = LoadRacingLine(node->GetString("ghostline_basename", node->GetString("line_basename", "")), center);
}

// Read consecutive lines starting at line1 (required). A side beginning with l or r can match the grid.
// Read the check interval and reset the picks. Unused: loading transition regions.
inline LineSet::LineSet(ValueNode* set, LineSource* center) {
    int i;
    const char* prefix = "line";
    for (i = 1;; i++) {
        char key[0x10];
        char sideKey[0x20];
        const char* name;
        LineEntry* e;
        const char* side;
        SafeSprintf(key, sizeof(key), "%s%d", prefix, i);
        name = set->GetString(key, 0);
        if (!name || !lines.HasRoom()) {
            break;
        }
        e = lines.Add();
        e->line = LoadRacingLine(name, center);
        SafeStrCopy(sideKey, key, sizeof(sideKey));
        StrNCat(sideKey, "_side", sizeof(sideKey));
        side = set->GetString(sideKey, "");
        int sd;
        switch (*side) {
        case 'r':
            sd = 1;
            break;
        case 'l':
            sd = 0;
            break;
        default:
            sd = 2;
            break;
        }
        e->side = sd;
    }
    if (lines.count == 0) {
        GamePanic("ilresmgr: I expected at least \"line1\" in the racing line set");
    }
    ValueNode* regs = set->FindChild("legal_transition_regions");
    if (regs) {
        ValueNode* node;
        for (i = 0; (node = regs->GetChildAt(i)) != 0 && regions.HasRoom(); i++) {
            regions.Push(ParseBoundPoints(node));
        }
    }
    minT = set->GetFloat("min_change_t", 15.0f);
    maxT = set->GetFloat("max_change_t", 60.0f);
    DebugPrint("ilresmgr: %d line%s, %d region%s, on (%.1f->%.1f) cycle", lines.count,
                lines.count == 1 ? "" : "s", regions.count, regions.count == 1 ? "" : "s", minT, maxT);
    Reset();
}

// Builds the GetRacingLines manager once "ghostcar.res" is loaded: the event's centre line, and a LineSet when it has a
// racingline_set, else a SingleLine (ghostline_basename, else line_basename); BeginRacingLines calls it.
void LoadRacingLines(void) {
    LineSource* center;
    LineSource* racing;
    WaitForResourceSet("ghostcar.res");
    center = new ("clp") CenterSource;
    ValueNode* set = GetLineEventNode()->FindChild("racingline_set");
    if (set) {
        racing = new ("rlp") LineSet(set, center);
    } else {
        racing = new ("rlp") SingleLine(center);
    }
    gRacingLinesPtr = new ("ilresmgr") RacingLines(racing, center);
}

// Gives each of the kRaceCarSlots cars a line (car i gets line i mod the count) and its next change at gPhysicsTime
// plus a random minT to maxT; the LineSet constructor and RacingLines::Reset call it.
void LineSet::Reset(void) {
    f32 now = gPhysicsTime;
    LineEntry e;
    for (int i = 0; i < ARRAY_COUNT(cars); i++) {
        e = lines[i % lines.count];
        IdealLineRes* l = e.line;
        cars[i].next = now + GetRandomFloatInRange(4, minT, maxT);
        cars[i].line = l;
    }
}

// Deletes the global racing lines object and clears its pointer.
void FreeRacingLines(void) {
    delete gRacingLinesPtr;
    gRacingLinesPtr = 0;
}

// Returns the shared path set installed by LoadRacingLines and cleared by FreeRacingLines.
PathSet* GetRacingLines(void) { return gRacingLinesPtr; }
