// Grade schedule (0x8016071C-0x80160B14): the race grades' score thresholds for the current event, from the
// event's own grade table, else grades.val, else built-in defaults. Names are guesses apart from the strings.
// Main functions: GetGradeScoreThreshold, FindGradeForScore.
// Talks to: grades, eve; used by betarace, crushmaster, ringchal, zone and stdoverlay.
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

extern "C" {
int GetCareerPassingGrade(void);
}

void* operator new(size_t size, const char* tag);


#include "game/grades.h"

struct Schedule {
    s32 score[5];
};

const Schedule gDefaultGradeScores = {{8000000, 5000000, 2000000, 1000000, 500000}};

Grades* gGradeSchedule;
Schedule gGradeScores;

extern "C" {

void LoadGradeScheduleScores(ValueNode* node) {
    gGradeSchedule = new ("gradeschedule") Grades(node);
    for (int i = 0; i < 5; i++) {
        gGradeScores.score[i] = node->GetInt(GetGradeDisplayName(i), -1);
    }
}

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

int GetGradeScoreThreshold(int grade) {
    if (gGradeSchedule) {
        return gGradeSchedule->GetThreshold(grade);
    }
    return gGradeScores.score[grade];
}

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

int GetPassingGrade(void) {
    if (gGradeSchedule) {
        return gGradeSchedule->passing;
    }
    return 2;
}

int GetNeededGrade(void);

int GetCurrentGradeThreshold(void) { return GetGradeScoreThreshold(GetNeededGrade()); }

int GetNeededGrade(void) {
    int career_grade = GetCareerPassingGrade();
    return career_grade != -1 ? career_grade : GetPassingGrade();
}

void EndGradeSchedule(void) { ShutdownGradeSchedule(); }

}  // extern "C"
