// Grade schedule (0x8016071C-0x80160B14): the race grades' score thresholds for the current event, from the
// event's own grade table, else grades.val, else built-in defaults. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/raceopts.h"
#include "game/gamedb.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
const char* GetDifficultyTuningString(const char* name);  // tuning string
int GetCourseId(void);
}

void* operator new(size_t size, const char* tag);

const char* GetGradeDisplayName(int grade);

#include "game/grades.h"

struct Schedule {
    s32 score[5];
};

const Schedule lbl_802F9490 = {{8000000, 5000000, 2000000, 1000000, 500000}};

ModuleTag lbl_8055E2B0;
UnkStaticFFFF lbl_8055E2B8;
Grades* gGradeSchedule;
Schedule lbl_8042FD60;

static inline int HasNode(ValueNode* n, const char* name) { return n->FindChild(name) != 0; }

extern "C" {

void LoadGradeScheduleScores(ValueNode* t) {
    gGradeSchedule = new ("gradeschedule") Grades(t);
    for (int i = 0; i < 5; i++) {
        lbl_8042FD60.score[i] = t->GetInt(GetGradeDisplayName(i), -1);
    }
}

void SetDefaultGradeScores(void) {
    for (int i = 0; i < 5; i++) {
        lbl_8042FD60.score[i] = lbl_802F9490.score[i];
    }
}

void ResetScoreTable(void) {
    if (gGradeSchedule) {
        delete gGradeSchedule;
        gGradeSchedule = 0;
    }
    for (int i = 0; i < 5; i++) {
        lbl_8042FD60.score[i] = -1;
    }
}

void LoadGradeSchedule(void) {
    int ok;
    const char* file;
    ResetScoreTable();
    file = "grades.val";
    ok = 0;
    const char* key = "grades";
    ValueNode* ev = GetEvent(fn_801769CC()->event)->node;
    const char* name = GetDifficultyTuningString("grade_table");
    if (HasNode(ev, name)) {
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
    return lbl_8042FD60.score[grade];
}

int FindGradeForScore(int score) {
    if (gGradeSchedule) {
        return gGradeSchedule->Find(score);
    }
    for (int i = 0; i < 5; i++) {
        if (lbl_8042FD60.score[i] >= 0 && score >= lbl_8042FD60.score[i]) {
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

int fn_80160AB4(void);

int GetCurrentGradeThreshold(void) { return GetGradeScoreThreshold(fn_80160AB4()); }

int fn_80160AB4(void) {
    int g = GetCourseId();
    return g != -1 ? g : GetPassingGrade();
}

void fn_80160AE4(void) { ResetScoreTable(); }

}  // extern "C"
