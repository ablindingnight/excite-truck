// Grade schedule (0x8016071C-0x80160B14): the race grades' score thresholds for the current event, from the
// event's own grade table, else grades.val, else built-in defaults. Names are guesses apart from the strings.
// Main functions: GetGradeScoreThreshold, FindGradeForScore.
// Talks to: grades, eve; used by betarace, crushmaster, ringchal, zone and stdoverlay.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/haschild.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
const char* GetDifficultyTuningString(const char* name);  // tuning string
int GetCareerPassingGrade(void);
}

void* operator new(size_t size, const char* tag);

const char* GetGradeDisplayName(int grade);

#include "game/grades.h"

struct Schedule {
    s32 score[5];
};

const Schedule gDefaultGradeScores = {{8000000, 5000000, 2000000, 1000000, 500000}};

Grades* gGradeSchedule;
Schedule gGradeScores;

extern "C" {

void LoadGradeScheduleScores(ValueNode* t) {
    gGradeSchedule = new ("gradeschedule") Grades(t);
    for (int i = 0; i < 5; i++) {
        gGradeScores.score[i] = t->GetInt(GetGradeDisplayName(i), -1);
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
    ValueNode* ev = GetEvent(GetPhysicsRaceOpts()->event)->node;
    const char* name = GetDifficultyTuningString("grade_table");
    if (HasChild(ev, name)) {
        LoadGradeScheduleScores(ev->FindChild(name));
        ok = 1;
    } else {
        ValueTable* vt = LoadValueTable(file);
        if (vt) {
            if (vt->HasChild(key)) {
                LoadGradeScheduleScores(vt->FindChild(key));
                ok = 1;
            } else {
                DebugPrint("GradeSchedule: couldn't find the grade table (\"%s\") in %s", key, file);
            }
            FreeValueTable(vt);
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
    int g = GetCareerPassingGrade();
    return g != -1 ? g : GetPassingGrade();
}

void fn_80160AE4(void) { ShutdownGradeSchedule(); }

}  // extern "C"
