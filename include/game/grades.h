#ifndef GAME_GRADES_H
#define GAME_GRADES_H
// An event's grade thresholds (grades.cpp): five score cutoffs (D's is always 0) and the passing grade, loaded from
// the event's grades table.
#include "game/common.h"

// Event score thresholds and passing grade. Find takes the first nonnegative
// threshold at or below the score.
class Grades {
public:
    // Leaves the grade thresholds and passing index unset. Contest calls Reset after member construction.
    Grades(void) {}
    Grades(ValueNode* table);
    // Discards the grade values without resetting them or freeing a source table.
    ~Grades(void) {}
    void Load(ValueNode* table);
    int Find(int score);
    int GetThreshold(int grade);
    void Reset(void);
    // Find takes the first nonnegative threshold at or below the score. Load forces grade D to zero.
    s32 thresholds[5];  // offset 0x0
    // Largest passing grade index. Load falls back to 2 if no grade name matches.
    s32 passing;        // offset 0x14
};

// grades.cpp's functions, as it defines them.
const char* GetGradeDisplayName(int grade);
int FindGrade(const char* name);

#endif
