#ifndef GAME_PATHCAREER_H
#define GAME_PATHCAREER_H
// The Path / Bracket / Contest classes (other members in eventpath.cpp) and shared career declarations: 7 of
// pathcareer.cpp's functions, 8 of eventpath.cpp's, 12 of unlocks.cpp's, a few of achieve, achview, evpath, driver,
// keybd and mcsys. pathcareer.cpp's callers: popwarn (RunCareer, IsCareerDone, AddSneakerScores), app
// (RegisterCareerCallbacks), unlocks (IsCareerDone, GetCurrentSlotPoints), gradesched and loading
// (GetCareerPassingGrade), amaster (CareerAdjustDamage), mroll and gamedo (FilterAvailableCars).
#include "game/achieve.h"
#include <string.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/eventpath.h"
#include "game/eve.h"
#include "game/league.h"
#include "game/race.h"
#include "game/driver.h"
#include "game/ident.h"
#include "game/mcsys.h"
#include "game/log.h"
#include "game/gamedb.h"

#include "game/grades.h"

#include "game/sessionscreen.h"

#include "game/achquery.h"

// One event of a bracket at one difficulty: its grade table, best (the saved score), topGradeScore
// (GetEventTopGradeScore: the first set score cutoff of the grade table, a score rather than a grade), and the flags
// passed (set from IsContestPassed), open (IsContestOpen) and done (HasContestTopGrade). Its destructor invalidates
// it (Invalidate).
class Contest : public IContest {
public:
    // Starts the contest invalid with all five grade thresholds at -1. The passing grade is left alone.
    Contest(void) {
        valid = 0;
        grades.Reset();
    }
    ~Contest(void);
    // Returns the friendly name of the event's track override, falling back to the track selected by its ID.
    const char* TrackName(void) const {
        EventInfo* e = GetEvent(event);
        if (e->node->Has("track")) {
            return GetTrackFriendlyName(e->node->GetValue("track"));
        }
        return GetTrackFriendlyName(GetTrack(e->track)->name);
    }
    // Unused contest name query. Reads the event node's internal name key through the stored event id.
    const char* Name(void) const { return GetEvent(event)->node->GetValue("name"); }
    // Unused type lookup. Returns the event type table's internal name for this contest's event.
    const char* TypeName(void) const { return GetEventTypeName(GetEvent(event)->type); }
    // Unused display-name query. Looks up display_name by event type, independently of the contest's friendly name.
    const char* TypeDisplayName(void) const { return GetEventTypeDisplayName(GetEvent(event)->type); }
    // Fetches friendly_name directly from the contest's event node without a track-name fallback.
    const char* FriendlyName(void) const { return GetEvent(event)->node->GetValue("friendly_name"); }
    int Best(void) const { return best; }
    // Returns the grade of the saved best score, or -1 if there is no best score.
    int BestGrade(void) {
        if (hasBest) {
            return GradeOf(best);
        }
        return -1;
    }
    // Returns the index of the first nonnegative threshold the score meets, or -1 if none qualifies.
    int GradeOf(int score) { return grades.Find(score); }
    // Unused threshold query. Indexes the contest's grade table directly and can return -1 for an unset grade.
    int Threshold(int grade) { return grades.GetThreshold(grade); }
    int EventId(void) { return event; }
    int Difficulty(void) { return difficulty; }
    // Returns the passing grade index from the contest's grade table, which PassScore uses as a subscript.
    int Passing(void) { return grades.passing; }
    // Looks up the score threshold for the passing grade, including -1 for a missing threshold.
    int PassScore(void) { return grades.GetThreshold(Passing()); }
    int TopGradeScore(void) { return topGradeScore; }
    int Passed(void);
    int Open(void);
    int Done(void);
    int LoadEvent(ValueNode* n);
    void Invalidate(void);
    // LoadEvent returns this flag. Only an event_goal can leave it set, and Invalidate clears it.
    u8 valid;          // offset 0x4
    // Saves the path node before the event check. The contest lookup uses the argument and never rereads this copy.
    ValueNode* node;   // offset 0x8
    // First case-insensitive contest name match supplies the event ID for the current slot and difficulty score lookup.
    s32 event;         // offset 0xC
    // The top high-score row's grade is the passing grade or better (career: the tier's grade table; challenge: the
    // event_goal's passing_grade). Read only by career code (evpath.cpp, RunCareerPath); Challenge reads only done.
    u8 passed;         // offset 0x10
    // Always true for both career and challenge contests. The combined path unlock check therefore follows the bracket.
    u8 open;           // offset 0x11
    // Only a stored grade of zero counts toward a perfect bracket. Merely meeting the passing grade is insufficient.
    u8 done;           // offset 0x12
    // The first matching event supplies the difficulty's grade table. A missing table leaves the reset thresholds.
    Grades grades;     // offset 0x14
    // First nonnegative threshold in grades 0 to 4, else zero. It adds to the maximum and caps scores if requested.
    s32 topGradeScore; // offset 0x2C
    // Oracle difficulty saved for an event_goal. Both the grade table lookup and the slot high score use this value.
    s32 difficulty;    // offset 0x30
    // Saved score or zero when absent. BestGrade grades this value against the loaded thresholds if a record exists.
    s32 best;          // offset 0x34
    // Distinguishes a saved zero from no score. Without a record BestGrade returns -1 and skips the grade table.
    u8 hasBest;        // offset 0x38
};

// A group of up to 6 contests with an id, a name, a difficulty and a text, flagged passed, open, all done and gated.
// Its destructor clears it (Clear).
class Bracket : public IBracket {
public:
    // Starts invalid. Validation sets valid, then clears it for a null node, low difficulty or no usable contest.
    Bracket(void) { valid = 0; }
    ~Bracket(void);
    const char* Id(void) { return id; }
    const char* Name(void) { return name; }
    int Difficulty(void) { return difficulty; }
    // Counts the entries kept in the contest array after failed event loads are removed.
    int Count(void) { return contests.count; }
    // Returns an interface pointer into the bracket's contest storage without checking i against the count.
    IContest* Get(int i) { return &contests.data[i]; }
    int Passed(void) { return passed; }
    int Open(void) { return open; }
    int AllDone(void) { return allDone; }
    int Gated(void) { return gated; }
    const char* Text(void) { return text; }
    int ValidateAndInitialize(ValueNode* n);
    void Clear(void);
    // A bracket needs a node, sufficient difficulty and at least one loaded contest to stay in the path.
    u8 valid;                    // offset 0x4
    // Validation saves the source node even for a rejected bracket. Child loading uses the argument directly.
    ValueNode* node;             // offset 0x8
    // The cup bar looks up both its picture file and frame by this identifier. Progress checks use the bracket name.
    const char* id;              // offset 0xC
    // bracket_name used for progress, unlocks and path text when contests remain. Clear drops the pointer.
    const char* name;            // offset 0x10
    // Stores current difficulty after the minimum check. The first bracket sets the cup screen title and colors.
    s32 difficulty;              // offset 0x14
    // The bracket's events (6 at most): ValidateAndInitialize loads one per child, Clear empties; Count and Get use it.
    FixedSimpleArray<Contest, 6> contests;  // offset 0x18
    // Passed or unlocked career cups clear this help. Locked cups keep it. Challenge builds its own text.
    char text[100];              // offset 0x18C
    // Records whether the bracket was passed. A separate check requires the top grade on every contest.
    u8 passed;                   // offset 0x1F0
    // The list requires both bracket and contest access. The cup bar's unlock-all bypass has no menu binding.
    u8 open;                     // offset 0x1F1
    // A nonempty bracket starts perfect and loses that status if any retained contest lacks a grade-zero score.
    bool allDone;                // offset 0x1F2
    // Only Diamond specifies a minimum difficulty. It keeps this flag after the player meets the medium requirement.
    u8 gated;                    // offset 0x1F3
};

// A career or challenge path: up to 6 brackets. career is 1 for both kinds (both loaders pass 1). Its destructor
// unloads it (Unload).
class Path : public IPath {
public:
    // Starts with no value table. Both the career and challenge loaders later set the career flag to one.
    Path(void) : table(0) {}
    ~Path(void);
    // Reports the number of brackets retained after validation, independent of whether they are unlocked.
    int Count(void) { return brackets.count; }
    // Returns the address of bracket i in the path's fixed array without testing the index or unlock state.
    IBracket* Get(int i) { return &brackets.data[i]; }
    // Returns career, 1 for challenge paths too. Its only caller, RunCareerPath, gets only career paths.
    int IsCareer(void) { return career; }
    void LoadBrackets(const char* file, u8 is_career);
    void Unload(void);
    // Owned path table. Load frees it if no bracket survives validation. Unload clears the brackets before freeing it.
    ValueTable* table;           // offset 0x4
    // Brackets kept in file order after validation. If none remain, LoadBrackets frees the table.
    FixedSimpleArray<Bracket, 6> brackets;  // offset 0x8
    // Both loaders set this to 1. Only career progress tests it. Challenge results use a separate completion check.
    u8 career;                   // offset 0xBCC
};

void TallyRunAchievements(void);
Path* GetCareerPath(int i);
Path* GetChallengePath(int i);
bool IsCareerPathPassed(int i);
int IsCareerPathDone(int i);
int IsCareerDone(int i);
int IsEventPathDone(IPath* p);
void CalculateUncappedDifficultyScores(int difficulty, s32* total, s32* max);
void CalculateCappedDifficultyScores(int difficulty, s32* total, s32* max);
void AddSneakerHighScores(void);
void LoadEvPathAssets(void);
void FreeEvPathAssets(void);

int GetLastKeyChannel(void);
void AddMemCardChunk(u32 tag, u32 version, void* data, s32 size, void (*reset)(int));
void RegisterCareerCallbacks(void);
void RunCareer(int which);
void AddSneakerScores(void);
s32 GetCareerPassingGrade(void);
void CareerAdjustDamage(int, struct PlayerLook*);
s32 GetCurrentSlotPoints(void);

void AchievementsCommitSession(void);
void AchSetScoreLimiter(unsigned char enable);
int CountVehiclesNamed(const char* chassis);
int IsCarUnlocked(const char* name);
s32 GetMaxExcitePoints(void);
const char* GetSpecialChassis(const char* name);
extern "C++" BOOL IsSpecialChassisUnlocked(const char* name);
const char* GetUnlockReason(const char* name);
int AllExtremeCarsUnlocked2(void);
int IsExtremeChassisUnlocked(void);
const char* GetAllExtremesChassis(void);
const char* GetExtremeUnlockReason(void);
int IsCareerComplete(void);
const char* GetCareerCompletedChassis(void);
int IsUnlockAll(void);

// Unloads a path on destruction, clearing its brackets before freeing the table if one is present.
inline Path::~Path(void) { Unload(); }

// Invalidates the bracket's remaining contests, empties the list and drops its name on destruction.
inline Bracket::~Bracket(void) { Clear(); }

// Clears the contest's validity flag as each fixed storage slot is destroyed.
inline Contest::~Contest(void) { Invalidate(); }

// The paths of one save slot: 3 career paths and 2 challenge paths.
struct SlotPaths {
    // Three ep_career.val paths per slot, indexed by difficulty. GetCareerPath selects the current slot.
    Path career[3];  // offset 0x0
    // Two ep_chal.val paths per slot. The loader sets the career flag on these paths too.
    Path chal[2];    // offset 0x2370
};

// The career figures saved per slot in the 'PCRR' chunk: points and percent. Nothing uses them (pathcareer.cpp top).
struct CareerSave {
    // Sum of the top high-score rows over the three tiers' career events, uncapped. Read only by the unused
    // GetCareerSlotPoints, on unlocks.cpp's non-car IsUnlocked branch, which no caller takes.
    s32 points;   // offset 0x0
    // Career completion, 0-100: capped scores x 100 over their maximum, three difficulties; saved in PCRR, never read.
    s32 percent;  // offset 0x4
};

#endif
