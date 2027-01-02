// Turns a score into a letter grade and reads the passing grade from a table.
// Race setup tries the event's table for this difficulty first, then the shared grade table.
// The game tries S, A, B, C and D in order and gives the first grade whose minimum the score reaches.
// It skips missing or negative minimums for S through C. Loading a table always sets D's minimum to zero,
// even if the table specifies a higher score. A score below every minimum gets no grade.
// Excite Race checks the event's passing grade, which defaults to B if the letter is missing or unknown.
// Challenge sets a goal for each event. All six require S. Both modes check the grade on the player's
// best saved score for that event and difficulty. No saved score means no pass.
// When the player returns to an event in a cup they have passed, the Excite Race loading screen shows
// how many stars it takes to earn S. The event's passing grade stays the same.
// Results screens use a special symbol for S and ordinary letters for A through D.
// Talks to: gradesched, eventpath, pathcareer, loading, awards, recscreen.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"


#define NUM_GRADES 5

const char* const gGradeNames[NUM_GRADES] = {"S", "A", "B", "C", "D"};
const char* const gGradeIcons[NUM_GRADES] = {"\\GRADE_S", "A", "B", "C", "D"};

#include "game/grades.h"


// Gives the symbol for S or the letter for A through D. The game assumes the grade is in that range.
const char* GetGradeDisplayName(int grade) {
    return gGradeIcons[grade];
}

// Matches a Challenge goal to an uppercase grade letter exactly and reports no match for any other spelling.
int FindGrade(const char* name) {
    for (int i = 0; i < NUM_GRADES; i++) {
        if (gGradeNames[i] != NULL && strcmp(gGradeNames[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

// Sets all five minimums to minus one for a new contest. No score qualifies until the table loads.
void Grades::Reset(void) {
    for (int i = 0; i < sizeof(thresholds) / sizeof(thresholds[0]); i++) {
        thresholds[i] = -1;
    }
}

// Sets up the score minimums and passing grade from a table.
Grades::Grades(ValueNode* table) {
    Load(table);
}

// Accepts either case for the passing letter and uses B if the letter is missing or unknown.
// Reads each minimum by letter and replaces D's minimum with zero.
void Grades::Load(ValueNode* table) {
    const char* name;
    int i;

    passing = -1;
    name = table->GetString("passing_grade", "default_bad_grade");
    for (i = 0; i < NUM_GRADES; i++) {
        if (strcasecmp(gGradeNames[i], name) == 0) {
            passing = i;
        }
    }
    if (passing == -1) {
        passing = 2;
    }
    i = NUM_GRADES;
    while (i-- > 0) {
        thresholds[i] = table->GetInt(gGradeNames[i], -1);
    }
    thresholds[4] = 0;
}

// Returns the highest grade the score earns, or no grade if none qualifies.
int Grades::Find(int score) {
    for (int i = 0; i < NUM_GRADES; i++) {
        if (thresholds[i] >= 0 && thresholds[i] <= score) {
            return i;
        }
    }
    return -1;
}

// Returns the stored minimum. A missing minimum gives minus one, except that loading always sets D's to zero.
int Grades::GetThreshold(int grade) {
    return thresholds[grade];
}
