#ifndef GAME_STATISTIC_H
#define GAME_STATISTIC_H

// Tracked career/race statistic wrapper class (stats.cpp; used by awards, carpick, evpath, mstats, recscreen).
#include "game/common.h"
#include "game/vehchoice.h"

class StatEntry;  // stats.cpp

// A tracked statistic (stats.cpp): one identity/type/event/difficulty record with a default and a committed value; Real
// and Int variants. awards, carpick, evpath, frname, mstats and recscreen use it.
class Statistic {
public:
    Statistic(int identity, u32 type, s32 event, int difficulty);
    s32 GetEvent(void);
    u32* GetDefaultPtr(void);
    u32* GetValuePtr(void);
    void SetRaw(u32 v);
    BOOL HasValue(void);
    u32 GetType(void);
    BOOL HasDefault(void);
    char* Format(char* buf, int size);
    VehicleChoice GetChoice(void);
    BOOL IsBetterThan(const Statistic* other) const;
    void Commit(void);
    void Revert(void);

    // Profile slot for this stat. Commit marks it used only for a dirty entry other than gNullStatEntry.
    s32 identity;       // offset 0x0
    // Stat key used with the contest name for the entry and default. Also selects how Format prints the value.
    u32 type;           // offset 0x4
    // For race times a nonnegative event selects lower scores for Excite and higher scores for other event types.
    s32 event;          // offset 0x8
    // Selects the saved value and vehicle choice within an entry. Revert reads the same difficulty slot.
    s32 difficulty;     // offset 0xC
    // A named contest can use the shared default if its own entry is missing. Record checks prefer a saved value.
    u8 has_default;     // offset 0x10
    // A named default holds an integer or the bits of a float. The statistic type decides how to read it.
    u32 default_value;  // offset 0x14
    // The saved record for its contest (GetOrCreateStat), or gNullStatEntry when the event has no contest name.
    StatEntry* entry;   // offset 0x18
    // Working value for this difficulty. RealStatistic reads the bits as a float and IntStatistic as a signed integer.
    u32 value;          // offset 0x1C
    // SetRaw makes HasValue true before commit. Commit clears this even for the null entry and Revert clears it too.
    u8 dirty;           // offset 0x20
};

// The name is the game's: stats.cpp panics with "RealStatistic: stat type %x has invalid compare type %x!".
class RealStatistic : public Statistic {
public:
    RealStatistic(int identity, u32 type, s32 event, int difficulty);
    f32 GetDefault(void);
    f32 GetValue(void);
    void SetValue(f32 v);
    BOOL IsNewRecord(f32 v);
};

// The name is the game's: stats.cpp panics with "IntStatistic: stat type %x has invalid compare type %x!".
class IntStatistic : public Statistic {
public:
    IntStatistic(int identity, u32 type, s32 event, int difficulty);
    s32 GetDefault(void);
    s32 GetValue(void);
    void SetValue(s32 v);
    BOOL IsNewRecord(s32 v);
};

#endif
