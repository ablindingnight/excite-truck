// Race grades S-D: names, display names, and per-grade score thresholds
// read from a .val table.
// Keys include "passing_grade" and "default_bad_grade".
// Talks to: eve; used by gradesched, loading and the results screens.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"


#define NUM_GRADES 5

const char* const gGradeNames[NUM_GRADES] = {"S", "A", "B", "C", "D"};
const char* const gGradeIcons[NUM_GRADES] = {"\\GRADE_S", "A", "B", "C", "D"};

#include "game/grades.h"


// Returns the grade's icon string by index without checking the range.
const char* GetGradeDisplayName(int grade) {
    return gGradeIcons[grade];
}

// Looks up the exact grade name for IsChallengeContestPassed, returning -1 if no name matches.
int FindGrade(const char* name) {
    for (int i = 0; i < NUM_GRADES; i++) {
        if (gGradeNames[i] != NULL && strcmp(gGradeNames[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

// Sets every grade threshold to -1 so none qualifies for a score.
void Grades::Reset(void) {
    for (int i = 0; i < sizeof(thresholds) / sizeof(thresholds[0]); i++) {
        thresholds[i] = -1;
    }
}

// Loads the thresholds, forces threshold 4 to zero and defaults an unrecognized passing grade to index 2.
Grades::Grades(ValueNode* table) {
    Load(table);
}

// Reads table: passing from "passing_grade" (grade 2, "B", when it names none) and each grade's threshold from the
// key with its name, "D"'s forced to 0.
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

// Returns the first qualifying grade index for FindGradeForScore and GradeOf, or -1 if none qualifies.
int Grades::Find(int score) {
    for (int i = 0; i < NUM_GRADES; i++) {
        if (thresholds[i] >= 0 && thresholds[i] <= score) {
            return i;
        }
    }
    return -1;
}

// Returns the indexed grade threshold, including -1 for an unset entry.
int Grades::GetThreshold(int grade) {
    return thresholds[grade];
}
