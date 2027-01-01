// Turns the race score into a grade and supplies the score needed for the target grade.
// Race setup looks for the difficulty's grade table in the event, then falls back to grades.val.
// The game awards the first grade from S down to D whose minimum the score reaches. Missing or negative minimums
// are skipped. A loaded table always starts D at zero. The table sets the passing grade, defaulting to B.
// In Excite Race, Stars Needed targets the event's passing grade unless the player had already passed
// the cup on entry. Then the target is S. The target leaves the grade earned for a score unchanged.
// Other events use the passing grade as the target.
// The results and replay menus start on Next if this race meets the target or if the profile's best
// saved result for this event and difficulty does. Otherwise they start on Retry. Versus skips the test
// and starts on Next. Race cleanup clears the table.
// Talks to: aidriver, difficulty, grades, pathcareer, betarace, awards, zone, ringchal, crushmaster, overlay, replay.
#include "game/mem.h"
#include "game/common.h"
#include "game/gradesched.h"
#include "game/difficulty.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/haschild.h"
#include "game/pathcareer.h"




#include "game/grades.h"

const s32 gDefaultGradeScores[5] = {8000000, 5000000, 2000000, 1000000, 500000};

Grades* gGradeSchedule;
s32 gGradeScores[5];

// Reads minimum scores by letter and sets D to zero. A separate read uses the display names, including
// the icon for S, and stores -1 for missing names. Scoring uses the first set while the table is loaded.
void LoadGradeScheduleScores(ValueNode* node) {
    gGradeSchedule = new ("gradeschedule") Grades(node);
    for (int i = 0; i < 5; i++) {
        gGradeScores[i] = node->GetInt(GetGradeDisplayName(i), -1);
    }
}

// Unused: the shared grade table ships with the game. If both tables were missing, the minimums from
// S through D would be 8000000, 5000000, 2000000, 1000000 and 500000.
void SetDefaultGradeScores(void) {
    for (int i = 0; i < 5; i++) {
        gGradeScores[i] = gDefaultGradeScores[i];
    }
}

// Drops the previous table and marks all five saved minimums as missing before loading or on race cleanup.
void ShutdownGradeSchedule(void) {
    if (gGradeSchedule) {
        delete gGradeSchedule;
        gGradeSchedule = 0;
    }
    for (int i = 0; i < 5; i++) {
        gGradeScores[i] = -1;
    }
}

// Looks for the table named by the difficulty in this event. If absent, tries the shared grades in grades.val.
// Unused: the game would use the built-in scores if the shared table were missing too.
void LoadGradeSchedule(void) {
    int ok;
    const char* file;
    ShutdownGradeSchedule();
    file = "grades.val";
    ok = 0;
    const char* key = "grades";
    ValueNode* event_node = GetEvent(GetPhysicsRaceOpts()->event)->node;
    const char* name = GetDifficultyTuningString("grade_table");
    if (HasChild(event_node, name)) {
        LoadGradeScheduleScores(event_node->FindChild(name));
        ok = 1;
    } else {
        ValueTable* table = LoadValueTable(file);
        if (table) {
            if (table->HasChild(key)) {
                LoadGradeScheduleScores(table->FindChild(key));
                ok = 1;
            } else {
                DebugPrint("GradeSchedule: couldn't find the grade table (\"%s\") in %s", key, file);
            }
            FreeValueTable(table);
        } else {
            DebugPrint("GradeSchedule: couldn't load %s", file);
        }
    }
    if (!ok) {
        DebugPrint("GradeSchedule: initializing with default schedule");
        SetDefaultGradeScores();
    }
}

// The score a grade needs: from the grade table when there is one, else from the loaded thresholds.
int GetGradeScoreThreshold(int grade) {
    if (gGradeSchedule) {
        return gGradeSchedule->GetThreshold(grade);
    }
    return gGradeScores[grade];
}

// Returns the best grade the score qualifies for.
// Unused: without a table, a score below all five built-in minimums would still earn D.
int FindGradeForScore(int score) {
    if (gGradeSchedule) {
        return gGradeSchedule->Find(score);
    }
    for (int i = 0; i < 5; i++) {
        if (gGradeScores[i] >= 0 && score >= gGradeScores[i]) {
            return i;
        }
    }
    return 4;
}

// Uses the loaded table's passing grade, which defaults to B.
// Unused: without a table the game would also choose B.
int GetPassingGrade(void) {
    if (gGradeSchedule) {
        return gGradeSchedule->passing;
    }
    return 2;
}


// The score threshold of the needed grade.
int GetCurrentGradeThreshold(void) { return GetGradeScoreThreshold(GetNeededGrade()); }

// In Excite Race, uses the target chosen on entering the event, and retries keep it.
// Elsewhere, uses the passing grade from the grade table.
int GetNeededGrade(void) {
    int career_grade = GetCareerPassingGrade();
    return career_grade != -1 ? career_grade : GetPassingGrade();
}

// Deletes any loaded grade schedule and resets all five grade scores to -1 at AI race teardown.
void EndGradeSchedule(void) { ShutdownGradeSchedule(); }
