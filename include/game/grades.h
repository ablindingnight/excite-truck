#ifndef GAME_GRADES_H
#define GAME_GRADES_H
// Race results and the event menus use these rules to turn scores into grades.
#include "game/common.h"

// The score needed for each grade and the lowest grade that passes.
class Grades {
public:
    // Leaves the minimums and passing grade unset. A new contest then sets all five minimums to minus one.
    Grades(void) {}
    Grades(ValueNode* table);
    // Discards the grades without resetting them or freeing the source table.
    ~Grades(void) {}
    void Load(ValueNode* table);
    int Find(int score);
    int GetThreshold(int grade);
    void Reset(void);
    // Minimum scores from S to D. Loading a table sets D's minimum to zero.
    s32 thresholds[5];  // offset 0x0
    // Lowest passing grade in the table. When loading the table, the game uses B for a missing or unknown letter.
    s32 passing;        // offset 0x14
};

// grades.cpp's functions, as it defines them.
const char* GetGradeDisplayName(int grade);
int FindGrade(const char* name);

#endif
