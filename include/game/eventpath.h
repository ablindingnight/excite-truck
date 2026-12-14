#ifndef GAME_EVENTPATH_H
#define GAME_EVENTPATH_H
// eventpath.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"
#include "game/gtime.h"

#ifdef __cplusplus
extern "C" {
#endif

void LoadAllSlotPaths(void);
void UnloadAllSlotPaths(void);

#ifdef __cplusplus
}

// Career contest/bracket interfaces shared with pathcareer and the event-path screen.
// Existing slot names are unproven.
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

// Both career screens wait for the unlock flash before accepting input again.
struct UnlockFlash {
    UnlockFlash(void) { start = 0.0f; }

    void Begin(void) {
        start = GetElapsedSeconds();
        done = 0;
    }

    bool Update(void) {
        f32 now = GetElapsedSeconds();
        if (now < start || now - start > 1.5f) {
            done = 1;
        }
        return done != 0;
    }

    f32 start;
    u8 done;
};

#endif

#endif
