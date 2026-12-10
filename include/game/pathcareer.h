#ifndef GAME_PATHCAREER_H
#define GAME_PATHCAREER_H
// Shared by pathcareer.cpp and eventpath.cpp, which emits the classes' inlines after its static initializer.
#include "game/common.h"
#include "game/gamedb.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
int strcasecmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);
void AddMemCardChunk(u32 tag, u32 version, void* data, s32 size, void (*reset)(int));
void LoadEvPathAssets(void);
void FreeEvPathAssets(void);
int GetLastKeyChannel(void);
void SetPlayerController(int a, int b);
void ShowUnlockedCarsBetweenPoints(s32 a, s32 b, void* list, s32* x);
void TallyRunAchievements(void);
void SaveMemCard(void);
}

#include "game/grades.h"

#include "game/vehlist.h"

#include "game/achquery.h"

const char* GetTrackFriendlyName(const char* name);
const char* GetEventTypeName(u32 type);
const char* GetEventTypeDisplayName(u32 type);
int IdentGetCurrentSlot(void);
const char* IdentGetSlotName(int slot);
void IdentRegisterCallback(void (*cb)(int, int));
int IsUnlockAll(void);
int GetMaxExcitePoints(void);
int CountVehiclesNamed(const char* name);
int IsCarUnlocked(const char* name);
int IsSpecialChassisUnlocked(const char* name);
int IsExtremeChassisUnlocked(void);
int IsCareerComplete(void);
int AllExtremeCarsUnlocked2(void);
const char* GetAllExtremesChassis(void);
const char* GetCareerCompletedChassis(void);
const char* GetSpecialChassis(const char* name);
const char* ShowUnlockReason(const char* name);
const char* ShowExtremeUnlockReason(void);
int GetEveMode(void);
void UnloadEves(void);
void LoadModeEves(int mode);
void SetNumPlayers(int n);
void SetPlayer(int i, long driver, long vehicle, unsigned long color);
void SetPlayerName(const char* name, int i);
void ClearPlayer(int i);
void AchSetScoreLimiter(unsigned char on);
void AchievementsQuery(AchQuery* q);
void AchievementsCommitSession(void);

class IContest {
public:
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
    virtual int Unlocked(void) = 0;               // 0x40
    virtual int Open(void) = 0;                   // 0x44
    virtual int Done(void) = 0;                   // 0x48
    virtual int MaxGrade(void) = 0;               // 0x4C
};

class IBracket {
public:
    virtual ~IBracket(void) {}
    virtual const char* Name(void) = 0;          // 0xC
    virtual const char* Id(void) = 0;            // 0x10
    virtual int Difficulty(void) = 0;            // 0x14
    virtual int Count(void) = 0;                 // 0x18
    virtual IContest* Get(int i) = 0;            // 0x1C
    virtual int Unlocked(void) = 0;              // 0x20
    virtual int Open(void) = 0;                  // 0x24
    virtual int AllDone(void) = 0;               // 0x28
    virtual int Gated(void) = 0;                 // 0x2C
    virtual const char* Text(void) = 0;          // 0x30
};

class IPath {
public:
    virtual ~IPath(void) {}
    virtual int Count(void) = 0;            // 0xC
    virtual IBracket* Get(int i) = 0;       // 0x10
    virtual int IsCareer(void) = 0;         // 0x14
};

template <class T> struct FixedVec {
    FixedVec(T* d, int c) {
        data = d;
        cap = c;
        n = 0;
    }
    ~FixedVec(void) {
        data = 0;
        n = 0;
        cap = 0;
    }
    FixedVec& operator=(const FixedVec& o) {
        if (&o != this) {
            int c = o.n;
            if (cap < c) {
                c = cap;
            }
            n = c;
            for (int i = 0; i < n; i++) {
                data[i] = o.data[i];
            }
        }
        return *this;
    }
    int Count() const { return n; }
    void RemoveAt(int k) {
        if (k >= 0 && k < Count()) {
            if (k != Count() - 1) {
                data[k] = data[Count() - 1];
            }
            n--;
        }
    }
    T* data;  // offset 0x0
    s32 n;    // offset 0x4
    s32 cap;  // offset 0x8
};

template <class T, int N> struct InlineVec : FixedVec<T> {
    InlineVec(void) : FixedVec<T>(buf, N) {}
    T buf[N];
};

class Contest : public IContest {
public:
    Contest(void) {
        valid = 0;
        grades.Reset();
    }
    ~Contest(void);
    const char* TrackName(void) const {
        EventInfo* e = GetEvent(event);
        if (e->node->Has("track")) {
            return GetTrackFriendlyName(e->node->GetValue("track"));
        }
        return GetTrackFriendlyName(GetTrack(e->track)->name);
    }
    const char* Name(void) const { return GetEvent(event)->node->GetValue("name"); }
    const char* TypeName(void) const { return GetEventTypeName(GetEvent(event)->type); }
    const char* TypeDisplayName(void) const { return GetEventTypeDisplayName(GetEvent(event)->type); }
    const char* FriendlyName(void) const { return GetEvent(event)->node->GetValue("friendly_name"); }
    int Best(void) const { return best; }
    int BestGrade(void) {
        if (hasBest) {
            return GradeOf(best);
        }
        return -1;
    }
    int GradeOf(int score) { return grades.Find(score); }
    int Threshold(int grade) { return grades.GetThreshold(grade); }
    int EventId(void) { return event; }
    int Difficulty(void) { return difficulty; }
    int Passing(void) { return grades.passing; }
    int PassScore(void) { return grades.GetThreshold(Passing()); }
    int MaxGrade(void) { return bestGrade; }
    int Unlocked(void);
    int Open(void);
    int Done(void);
    u8 valid;          // offset 0x4
    ValueNode* node;   // offset 0x8
    s32 event;         // offset 0xC
    u8 unlocked;       // offset 0x10
    u8 open;           // offset 0x11
    u8 done;           // offset 0x12
    Grades grades;     // offset 0x14
    s32 bestGrade;     // offset 0x2C
    s32 difficulty;    // offset 0x30
    s32 best;          // offset 0x34
    u8 hasBest;        // offset 0x38
};

class Bracket : public IBracket {
public:
    Bracket(void) { valid = 0; }
    ~Bracket(void);
    const char* Id(void) { return id; }
    const char* Name(void) { return name; }
    int Difficulty(void) { return difficulty; }
    int Count(void) { return contests.n; }
    IContest* Get(int i) { return &contests.data[i]; }
    int Unlocked(void) { return unlocked; }
    int Open(void) { return open; }
    int AllDone(void) { return allDone; }
    int Gated(void) { return gated; }
    const char* Text(void) { return text; }
    u8 valid;                    // offset 0x4
    ValueNode* node;             // offset 0x8
    const char* id;              // offset 0xC
    const char* name;            // offset 0x10
    s32 difficulty;              // offset 0x14
    InlineVec<Contest, 6> contests;  // offset 0x18
    char text[100];              // offset 0x18C
    u8 unlocked;                 // offset 0x1F0
    u8 open;                     // offset 0x1F1
    bool allDone;                // offset 0x1F2
    u8 gated;                    // offset 0x1F3
};

class Path : public IPath {
public:
    Path(void) : table(0) {}
    ~Path(void);
    int Count(void) { return brackets.n; }
    IBracket* Get(int i) { return &brackets.data[i]; }
    int IsCareer(void) { return career; }
    ValueTable* table;           // offset 0x4
    InlineVec<Bracket, 6> brackets;  // offset 0x8
    u8 career;                   // offset 0xBCC
};

extern "C" {
void InvalidateContest(Contest* c);
void ClearBracket(Bracket* b);
void UnloadPath(Path* p);
}

inline Path::~Path(void) { UnloadPath(this); }

inline Bracket::~Bracket(void) { ClearBracket(this); }

inline Contest::~Contest(void) { InvalidateContest(this); }

struct SlotPaths {
    Path career[3];  // offset 0x0
    Path chal[2];    // offset 0x2370
};

struct CareerSave {
    s32 points;   // offset 0x0
    s32 percent;  // offset 0x4
};

struct CareerResult {
    u8 improved;    // offset 0x0
    s32 delta;      // offset 0x4
    s32 event;      // offset 0x8
    u8 newly[7];    // offset 0xC
};

struct CareerRun {
    s32 track;    // offset 0x0
    s32 index;    // offset 0x4
    s32 which;    // offset 0x8
    void* out;    // offset 0xC
};

extern "C" {
void InvalidateContest(Contest* c);
void ClearBracket(Bracket* b);
void UnloadPath(Path* p);
void LoadAllSlotPaths(void);
void UnloadAllSlotPaths(void);
Path* GetCareerPath(int i);
int IsCareerPathDone(int i);
int IsEventPathDone(IPath* p);
void fn_8027BCC0(int difficulty, s32* total, s32* max);
void fn_8027BCC8(int difficulty, s32* total, s32* max);
void AddSneakerHighScores(void);
VehicleList* CreateChassisList(int n);
int SelectVehicleAndColor(s32* vehicle, s32* x, int a, VehicleList* list, int b);
void RunEventStart(CareerRun* r);
int BrowseCareerEvent(s32* sel, IPath* path, CareerResult* res);
}

#endif
