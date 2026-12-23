// Grade schedule: the race grades' score thresholds for the current event, from the
// event's own grade table, else grades.val, else built-in defaults. Names are guesses apart from the strings.
// Main functions: GetGradeScoreThreshold, FindGradeForScore.
// Talks to: grades, eve; used by betarace, crushmaster, ringchal, zone and stdoverlay.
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

extern "C" {
}



#include "game/grades.h"

struct Schedule {
    s32 score[5];
};

const Schedule gDefaultGradeScores = {{8000000, 5000000, 2000000, 1000000, 500000}};

Grades* gGradeSchedule;
Schedule gGradeScores;

extern "C" {

// Builds the grade table from node and reads the 5 score thresholds by grade display name (-1 where a name is
// missing).
void LoadGradeScheduleScores(ValueNode* node) {
    gGradeSchedule = new ("gradeschedule") Grades(node);
    for (int i = 0; i < 5; i++) {
        gGradeScores.score[i] = node->GetInt(GetGradeDisplayName(i), -1);
    }
}

// Uses the built-in thresholds 8000000, 5000000, 2000000, 1000000 and 500000.
void SetDefaultGradeScores(void) {
    for (int i = 0; i < 5; i++) {
        gGradeScores.score[i] = gDefaultGradeScores.score[i];
    }
}

void ShutdownGradeSchedule(void) {
    if (gGradeSchedule) {
        delete gGradeSchedule;
        gGradeSchedule = 0;
    }
    for (int i = 0; i < 5; i++) {
        gGradeScores.score[i] = -1;
    }
}

// Picks the thresholds: the event's child named by the difficulty's grade_table if it has one, else the "grades" node
// of grades.val, else the built-in defaults (failures print a debug message).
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
    return gGradeScores.score[grade];
}

// The grade a score earns: from the grade table when there is one, else the first grade 0 to 4 with a threshold of 0
// or more that the score reaches (4 if none).
int FindGradeForScore(int score) {
    if (gGradeSchedule) {
        return gGradeSchedule->Find(score);
    }
    for (int i = 0; i < 5; i++) {
        if (gGradeScores.score[i] >= 0 && score >= gGradeScores.score[i]) {
            return i;
        }
    }
    return 4;
}

// The grade table's passing grade, else 2.
int GetPassingGrade(void) {
    if (gGradeSchedule) {
        return gGradeSchedule->passing;
    }
    return 2;
}


// The score threshold of the needed grade.
int GetCurrentGradeThreshold(void) { return GetGradeScoreThreshold(GetNeededGrade()); }

// The career's passing grade if it has one (not -1), else the passing grade.
int GetNeededGrade(void) {
    int career_grade = GetCareerPassingGrade();
    return career_grade != -1 ? career_grade : GetPassingGrade();
}

void EndGradeSchedule(void) { ShutdownGradeSchedule(); }

}  // extern "C"
