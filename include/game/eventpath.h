#ifndef GAME_EVENTPATH_H
#define GAME_EVENTPATH_H
// The contest, bracket and path interfaces, the career result structs, and some functions other files call: six of
// eventpath.cpp's (the rest are in pathcareer.h, pathevent.h), BrowseCareerEvent (evpath.cpp), RunEventStart (gamedo).
#include "game/common.h"
#include "game/gtime.h"

// Contest/bracket interfaces of career and challenge paths: pathcareer.h implements them; evpath, chalpath, carpick
// read them.
// passed = meets its grade; open (the game's "unlocked") = may be played.
class IContest {
public:
    // Leaves contest invalidation and score tally cleanup to the respective derived destructors.
    virtual ~IContest(void) {}
    virtual const char* TrackName(void) const = 0;      // 0xC
    virtual const char* Name(void) const = 0;           // 0x10
    virtual const char* TypeName(void) const = 0;       // 0x14
    virtual const char* TypeDisplayName(void) const = 0;  // 0x18
    virtual const char* FriendlyName(void) const = 0;   // 0x1C
    virtual int EventId(void) = 0;                // 0x20
    virtual int Difficulty(void) = 0;             // 0x24
    virtual int Best(void) const = 0;                   // 0x28
    virtual int BestGrade(void) = 0;              // 0x2C
    virtual int GradeOf(int score) = 0;           // 0x30
    virtual int Threshold(int grade) = 0;         // 0x34
    virtual int Passing(void) = 0;                // 0x38
    virtual int PassScore(void) = 0;              // 0x3C
    virtual int Passed(void) = 0;                 // 0x40
    virtual int Open(void) = 0;                   // 0x44
    virtual int Done(void) = 0;                   // 0x48
    virtual int TopGradeScore(void) = 0;          // 0x4C
};

// Event path bracket with indexed contests and separate Open, Passed and AllDone tests.
class IBracket {
public:
    // Does no work on the bracket's contests when the derived bracket is destroyed.
    virtual ~IBracket(void) {}
    virtual const char* Name(void) = 0;          // 0xC
    virtual const char* Id(void) = 0;            // 0x10
    virtual int Difficulty(void) = 0;            // 0x14
    virtual int Count(void) = 0;                 // 0x18
    virtual IContest* Get(int i) = 0;            // 0x1C
    virtual int Passed(void) = 0;                // 0x20
    virtual int Open(void) = 0;                  // 0x24
    virtual int AllDone(void) = 0;               // 0x28
    virtual int Gated(void) = 0;                 // 0x2C
    virtual const char* Text(void) = 0;          // 0x30
};

// Interface to a profile slot's career or challenge path. Exposes the bracket
// count, access by index and whether this is a career path.
class IPath {
public:
    // Leaves unloading the career or challenge brackets to Path's destructor.
    virtual ~IPath(void) {}
    virtual int Count(void) = 0;            // 0xC
    virtual IBracket* Get(int i) = 0;       // 0x10
    virtual int IsCareer(void) = 0;         // 0x14
};

// What a finished event changed.
struct CareerResult {
    // Set only for a positive change in the best score. The event screen then counts the new best up from the old one.
    u8 improved;    // offset 0x0
    // Change in the career best. A positive change starts the matching event's tally at the previous best.
    s32 delta;      // offset 0x4
    // Selected event ID. A positive best-score gain starts the tally only on the matching event bar.
    s32 event;      // offset 0x8
    // What this event made newly true: [0] contest passed, [1] contest at S, [2] bracket passed, [3] bracket all at S,
    // [4] every bracket of the path passed, [5] path done (all at S), [6] Mirror done; [0], [1], [3] are never read.
    u8 newly[7];    // offset 0xC
};

struct RaceStandings;

// The event to run and where to put its results.
struct CareerRun {
    // Track searched for the event and passed to RunSinglePlayerEvent together with the matching index.
    s32 track;           // offset 0x0
    // Event index within the track, initially -1. Both searches run backward and keep the lowest matching index.
    s32 index;           // offset 0x4
    // Career and challenge runs pass this to the race options and the mirror mode check.
    s32 difficulty;      // offset 0x8
    // Destination for the race listener's standings. RunRaceOrSolo copies the result only for a non-null pointer.
    RaceStandings* out;  // offset 0xC
};

// Both career screens hold their boxes for 1.5 s before accepting input again.
struct UnlockHold {
    // Zeros the start time only. Begin sets the clock and clears done when the hold starts.
    UnlockHold(void) { start = 0.0f; }

    // Records the current elapsed time in seconds and clears done to begin the hold.
    void Begin(void) {
        start = GetElapsedSeconds();
        done = 0;
    }

    // Marks the hold done after more than 1.5 seconds or if the clock moves before the start, and returns its status.
    bool Update(void) {
        f32 now = GetElapsedSeconds();
        if (now < start || now - start > 1.5f) {
            done = 1;
        }
        return done != 0;
    }

    // Elapsed seconds when the hold began (Begin; 0 before); Update ends it 1.5 s later, or if the clock goes back.
    f32 start;
    u8 done;  // Begin clears this. Update sets it after more than 1.5 s or if the clock goes back before start.
};

void LoadAllSlotPaths(void);
void UnloadAllSlotPaths(void);
int IsCareerPathDoneInSlot(int i, int slot);
int IsCareerPathDone(int i);
int IsChallengePathDoneInSlot(int i, int slot);
int IsChallengePathDone(int i);
int BrowseCareerEvent(s32* sel, IPath* path, const CareerResult* res);
void RunEventStart(CareerRun* s);

#endif
