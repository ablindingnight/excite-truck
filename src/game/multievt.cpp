// Multiplayer event menu (0x8024958C-0x8024BE04, "multi_evt.lyt" / "multi_country.lyt" /
// "multi_course.lyt"): choosing the location, course, event and difficulty for a multiplayer race,
// remembering the last choices ("last_mp_event_count", ...), and the stats table beside the course list.
// The pickers and pages are real classes (names unproven): their vtables, the inline members emitted after
// ChooseMultiplayerEvent and at the end of the unit, and the two this-adjust thunk pairs (0x8024BDDC..) are the compiler's.
// Talks to: eve, race, options, eventpath, mroll, gart.
#include "game/pathevent.h"
#include "game/common.h"
#include "game/controls.h"
#include "game/uiapi.h"
#include "game/eve.h"
#include "game/race.h"
#include "game/options.h"
#include "game/mem.h"
#include "game/uianime.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gamedb.h"
#include "game/menuwidget_inl.h"
#include "game/menustate.h"
#include "game/uitable.h"
#include <string.h>
#include "game/strcopy.h"


const char* gLastMpEventCountKey = "last_mp_event_count";
const char* gLastMpEveKey = "last_mp_eve";
const char* gLastMpDifficultyKey = "last_mp_difficulty";

// A set of named textures, one of which is drawn at a time (gart.cpp).
#include "game/dynotex.h"

// The course stats table (mstats.cpp).
#include "game/statstable.h"
#include "game/eventtype.h"

struct NamedValue {
    const char* name;
    s32 value;
};

struct NameEntry {
    s32 id;
    const char* name;
};


class VN {
public:
    virtual void v08(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual const char* v14(const char* key);
};

extern "C" {
int AreFirstTwoControllersConnected(void);
int ChooseMultiplayerEvent(s32* track, s32* eve, s32* diff, int testing);
}

void operator delete(void* p);

// The difficulty names (Difficulty picker page and the replay movie path).
extern const NameEntry gMultiDifficultyNames[3] = {{0, "Easy"}, {1, "Medium"}, {2, "Hard"}};
extern char gCareerEventTextureName[0x24];  // defined after sMenuEnd (.bss order)

extern PathEventList* gEventUnlockList;

extern u8 gMultiEventTesting;
extern char* gMultiEventStatsText;

// Copies at most n characters, always terminating.

char gCareerEventTextureName[0x24];
PathEventList* gEventUnlockList;
u8 gMultiEventTesting;
u8 gUseSoloRace;
char* gMultiEventStatsText;
u8 gMultiCourseChosen;
s32 gMultiEventMenuIndex = -1;

extern "C" {

// fn_802494F8..fn_80249588 are popwarn.cpp's ValueLabel/PopWarnValue inline methods (moved 2026-11-02).


int CheckTrackUnlock(EventInfo* event, const char* track) {
    u32 ok = event->type == kEventExcite;
    if (ok) {
        ok = FindPathEvent(*gEventUnlockList, event->id) != -1;
    }
    if (ok) {
        ok = gEventUnlockList->data[FindPathEvent(*gEventUnlockList, event->id)].unlocked;
    }
    return ok;
}

int AllowAnyTrack(EventInfo* ev, const char* track) { return 1; }

}  // extern "C"


struct EvPair {
    const char* track;  // offset 0x0
    EventInfo* ev;      // offset 0x4
};

// The event/track pairs the pickers choose from.
typedef DynamicSimpleArray<EvPair> EvPairs;


/* Class name unproven */
// Owns the event pairs for one menu run.
struct EvPairsRef {
    EvPairsRef(EvPairs* q) : p(q) {}
    // The default form allocates the pairs: retail's "ci-list" is a weak string of this inline, emitted last.
    EvPairsRef(void) : p(new ("ci-list") EvPairs(GetNumEvents())) {}
    ~EvPairsRef(void) {
        delete p;
        p = 0;
    }
    EvPairs* p;
};

// One course row of the picker.
struct EvPick {
    s32 track;         // offset 0x0
    s32 eve;           // offset 0x4
    const char* name;  // offset 0x8
};

#include "game/keycode.h"

// The preview movie of a track environment.
inline void MoviePath(char* buf, const char* env);

/* Class name unproven */
// Event picker page: the courses of the chosen location.
class EvPicker : public MenuWidget {
public:
    EvPicker(void) { f18 = -1; }
    virtual ~EvPicker(void) {
        f18 = -1;
        cur = 0;
        env = 0;
    }
    virtual const char* Current(void) { return ents[cur].name; }
    virtual void Prev(void) {
        s32 n = count;
        cur = (n + cur - 1) % n;
    }
    virtual void Next(void) { cur = (cur + 1) % count; }
    virtual void SetEnv(EvPairs** pairs, const char* env);  // 0x30
    virtual void Select(s32 track, s32 eve);               // 0x34
    virtual s32 Get(s32* track, s32* eve) {                 // 0x38
        EvPick* q = &ents[cur];
        s32 v1 = q->track;
        s32 v2 = q->eve;
        *track = v1;
        *eve = v2;
        return v1;
    }

    s32 cur;           // offset 0x10
    s32 count;         // offset 0x14
    s32 f18;           // offset 0x18
    const char* env;   // offset 0x1C
    EvPick ents[64];   // offset 0x20
};


// Location picker page: one row per track environment.
struct LocEntry {
    const char* name;  // offset 0x0, friendly name
    const char* env;   // offset 0x4
};

/* Class name unproven */
class LocPicker : public MenuWidget {
public:
    LocPicker(EvPairs** p, EvPicker* e, s32 lastTrack, s32 lastEve);
    virtual ~LocPicker(void) { cur = 0; }
    virtual const char* Current(void) { return list.data[cur].name; }
    virtual void Prev(void) {
        cur = (list.count + cur - 1) % list.count;
        events->SetEnv(pairs, list.data[cur].env);
        MoviePath(movie, list.data[cur].env);
    }
    virtual void Next(void) {
        cur = (cur + 1) % list.count;
        events->SetEnv(pairs, list.data[cur].env);
        MoviePath(movie, list.data[cur].env);
    }

    FixedSimpleArray<LocEntry, 0x20> list;  // offset 0x10
    s32 cur;                        // offset 0x11C
    EvPairs** pairs;                // offset 0x120
    EvPicker* events;               // offset 0x124
    char movie[0x20];               // offset 0x128
};

/* Class name unproven */
// Difficulty picker page.
class DiffPicker : public MenuWidget {
public:
    DiffPicker(s32 difficulty) {
        cur = 0;
        for (int i = 0; i < 3; i++) {
            if (difficulty == gMultiDifficultyNames[i].id) {
                cur = i;
                break;
            }
        }
    }
    virtual ~DiffPicker(void) {}
    virtual void Prev(void) {
        s32 v = cur - 1;
        cur = v > 0 ? v : 0;
    }
    virtual void Next(void) {
        s32 v = cur + 1;
        cur = v > 2 ? 2 : v;
    }
    virtual const char* Current(void) { return gMultiDifficultyNames[cur].name; }

    s32 cur;  // offset 0x10
};

/* Class name unproven */
// Stats page: the StatsTable of the chosen course.
class StatsPage : public StatsTable, public MenuState {
public:
    EvPicker* picker;  // offset 0x4C
    // This page owns its inherited widget-link reset after display construction.
    StatsPage(EvPicker* p) : MenuState(0) { unk14 = 0; picker = p; }
    virtual ~StatsPage(void) {}
    virtual void Update(void) {
        s32 a;
        s32 b;
        picker->Get(&a, &b);
        Show(FindTrackEvent(a, b)->id);
    }
};

/* Class name unproven */
// Course texture page: a DynoTex of the event pictures plus the chosen course.
class CourseTex : public DynoTex, public InitializedMenuState {
public:
    CourseTex(const PathEventList* unlocks);
    virtual ~CourseTex(void) {}
    virtual void Enter(void) { Pick(); }
    virtual void Update(void) { Pick(); }
    // Takes the chosen course from the event picker.
    void Pick(void);

    EvPicker* picker;  // offset 0x30
    s32 id;            // offset 0x34
    char name[100];    // offset 0x38
};

// One course row on the course list.
struct CourseSlot {
    char name[50];   // offset 0x0
    char name2[50];  // offset 0x32
    s32 open;        // offset 0x64
};

// One location on the location list.
struct GroupEntry {
    const char* name;  // offset 0x0
    u8 flag;           // offset 0x4
    u8 pad5[0x3];
};

/* Class name unproven */
// Location (country) screen of the multiplayer course choice ("multi_country.lyt").
class CountryScreen : public InitializedMenuState {
public:
    CountryScreen(PathEventList* l);
    virtual ~CountryScreen(void) {}
    virtual void Enter(void);
    virtual void Update(void);
    void Refresh(void);
    void Select(const char* name);
    const char* Name(int i);
    char* Course(int i);
    char* Cup(int i);
    s32* Lock(int i);

    FixedSimpleArray<GroupEntry, 10> groups;  // offset 0x18
    PathEventList* list;                     // offset 0x74
    CourseSlot slots[5];              // offset 0x78
    s32 sel;                          // offset 0x280
    u8 anyNew;                        // offset 0x284
};

/* Class name unproven */
// Course screen of one location ("multi_course.lyt").
class CourseScreen : public InitializedMenuState {
public:
    CourseScreen(const char* group, PathEventList* l);
    virtual ~CourseScreen(void) {}
    virtual void Enter(void);
    virtual void Update(void);
    void Refresh(void);
    void Select(s32 id);
    char* Name(void);
    const char* CourseName(int i);
    s32 CourseId(int i);
    DynoTex* Tex(void);
    s32* IdPtr(void);

    FixedSimpleArray<PathEvent*, 10> events;  // offset 0x18
    DynoTex tex;                    // offset 0x4C
    char name[50];                  // offset 0x64
    s32 id;                         // offset 0x98
    s32 sel;                        // offset 0x9C
};

// Definition ownership/order unproven: preserve actual per-use literal addresses.
// The name an event is listed under. The u8* parameter is retail's (the string label is
// @STRING@EventFriendlyName__FPUc).
inline const char* EventFriendlyName(u8* info) {
    EventInfo* event = (EventInfo*)info;
    return event->node->GetString("friendly_name", GetEventDisplayName(event->id));
}

inline void MoviePath(char* buf, const char* env) { SafeSprintf(buf, 0x20, "%s/race.%s", env, "m2v"); }

inline void CourseTex::Pick(void) {
    EvPicker* c = picker;
    if (c) {
        s32 track;
        s32 eve;
        c->Get(&track, &eve);
        EventInfo* ev = FindTrackEvent(track, eve);
        id = ev->id;
        const char* name_ = ((VN*)ev->node)->v14("friendly_name");
        SafeStrCopy(name, name_, 100);
    } else {
        id = -1;
        name[0] = 0;
    }
}

// Out of class, after MoviePath: retail's weak strings (reverse parse order) put this ctor's after "m2v".
inline CourseTex::CourseTex(const PathEventList* unlocks) : DynoTex(unlocks->count, 0) {
    for (int i = 0; i < unlocks->count; i++) {
        char buf[0x21];
        const char* name = ((VN*)GetEvent(unlocks->data[i].id)->node)->v14("name");
        const char* const prefix = "career_";
        if (!strncmp(name, prefix, strlen(prefix))) {
            name += strlen(prefix);
        }
        SafeSprintf(buf, 0x21, "/%s.tex", name);
        Add(unlocks->data[i].id, buf);
    }
}

extern u8 gUseSoloRace;

extern "C" {
void SortArray(void* base, int n, int size, int (*cmp)(u8*, u8*));
int UIDoMappedDialog(MenuDesc* desc, int x, int y, int modal);
int CompareStrings(const char** a, const char** b);
}

/* Constructor boundary unproven: constructs the complete selected location page. */
inline LocPicker::LocPicker(EvPairs** p, EvPicker* e, s32 lastTrack, s32 lastEve) {
    pairs = p;
    events = e;
    cur = 0;
    // One row per track environment of the pairs.
    list.count = 0;
    EvPairs* current;
    for (int i = 0; i < (current = *pairs)->count; i++) {
        const char* name = current->data[i].track;
        const char* env = GetTrackEnviron(name);
        int found = 0;
        for (int j = 0; j < list.count; j++) {
            if (!strcasecmp(list.data[j].env, env)) {
                found = 1;
                break;
            }
        }
        if (!found) {
            LocEntry* e = list.Add();
            e->name = GetTrackFriendlyName(name);
            e->env = env;
        }
    }
    SortArray(list.data, list.count, sizeof(LocEntry), (int (*)(u8*, u8*))CompareStrings);
    if (lastTrack >= 0 && lastTrack < GetNumTracks()) {
        const char* env = GetTrackEnviron(GetTrack(lastTrack)->name);
        for (int j = 0; j < list.count; j++) {
            if (!strcasecmp(env, list.data[j].env)) {
                cur = j;
                break;
            }
        }
    }
    events->SetEnv(pairs, list.data[cur].env);
    e->Select(lastTrack, lastEve);
    MoviePath(movie, list.data[cur].env);
}

// Stripped from the shipped game; only its message survives in the unit's .data.
// NOTE (legitimate source: invented name and body, linker-stripped in retail): reconstructed so the literal pool keeps the original offsets.
void MultiEvtTestingCheck(void) {
    if (!AreFirstTwoControllersConnected()) {
        GamePanic("Testing mode only allowed from Single Race path");
    }
}

extern "C" {

int UpdateMultiplayerEventMenu(s32* out) {
    const char* names[3] = {"Select Location", "Select Event", "Select Difficulty"};
    const char* src = names[UIGetMenuIndex()];
    SafeStrCopy(gMultiEventStatsText, src, 0x100);
    if (gMultiEventTesting && !AreFirstTwoControllersConnected()) {
        *out = -1;
        return 1;
    }
    return 0;
}

void SaveMultiEventMenuIndex(struct Window*) { gMultiEventMenuIndex = UIGetMenuIndex(); }

void RestoreMultiEventMenuIndex(void) { UISetMenuIndex(gMultiEventMenuIndex); }

// The multiplayer event menu: location, course, event count and AI strength, with the course picture,
// preview movie and stats. Starts from the remembered choices and remembers the new ones; returns 0 when
// backed out. In testing mode only the unlocked multiplayer events are offered.
int ChooseMultiplayerEvent(s32* track, s32* eve, s32* diff, int testing) {
    if (testing && !AreFirstTwoControllersConnected()) {
        return 0;
    }
    gMultiEventTesting = testing;
    gEventUnlockList = new ("sa") FixedSimpleArray<PathEvent, 0x80>;
    BuildPathEventList(gEventUnlockList);
    gUseSoloRace = 0;
    *track = -1;
    *eve = 5;
    *diff = 0;
    SyncOptionInt(0, gLastMpEventCountKey, eve);
    SyncOptionInt(0, gLastMpEveKey, track);
    EvPairsRef pairs;
    const char* name;
    EventInfo* ev;
    for (int i = 0; i < GetNumEvents(); i++) {
        ev = GetEvent(i);
        name = GetTrack(ev->track)->name;
        if ((testing ? CheckTrackUnlock : AllowAnyTrack)(ev, name)) {
            EvPair* d = pairs.p->Add();
            d->ev = ev;
            d->track = name;
        }
    }
    pairs.p->Shrink();
    EvPicker events;
    LocPicker loc(&pairs.p, &events, *track, *eve);
    CourseTex tex(gEventUnlockList);
    tex.picker = &events;
    tex.id = -1;
    tex.name[0] = 0;
    if (!testing) {
        SyncOptionInt(0, gLastMpDifficultyKey, diff);
    } else {
        *diff = 0;
    }
    DiffPicker level(*diff);
    StatsPage stats(&events);
    char statsText[0x100];
    statsText[0] = 0;
    gMultiEventStatsText = statsText;
    MenuItem items[] = {
        MenuItem(RestoreMultiEventMenuIndex),
        MenuItem(SaveMultiEventMenuIndex),
        MenuItem("#track", 0x10, 0, (MenuArg)&loc, 0),
        MenuItem("#event_count", 0x10, 0, (MenuArg)&events, 0),
        MenuItem("#ai_strength", 0x10, 0, (MenuArg)&level, 0),
        MenuItem(kKeyEscape, -1),
        MenuItem(kKeyEnter, -2),
        CaptionItem("#title", statsText, sizeof(statsText)),
        MenuItem("#course_name", tex.name),
        MenuItem("#trackmap", 0x12, &tex, 0, 0),
        MenuItem("#trackmap", 2, &tex.id, 0, 0),
        MenuItem(0, 5, (MenuState*)&tex, 0, 0),
        MenuItem("#track_movie", loc.movie, CaptionContext(0x20)),
        MenuItem("Stat", 0xD, &stats, 0, 0),
        MenuItem("Value", 0xD, &stats, 1, 0),
        MenuItem(0, 5, (MenuState*)&stats, 0, 0),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    const char* lyt = testing ? "multi_evt.lyt" : "track1.lyt";
    MenuDesc desc = {lyt, (MenuItem*)items, (int (*)(int*))UpdateMultiplayerEventMenu, 0, 0};
    int r = UIDoMappedDialog(&desc, -999, -999, 3);
    *track = events.ents[events.cur].track;
    *eve = events.ents[events.cur].eve;
    *diff = gMultiDifficultyNames[level.cur].id;
    SetOptionInt(0, gLastMpEveKey, *track);
    SetOptionInt(0, gLastMpEventCountKey, *eve);
    SetOptionInt(0, gLastMpDifficultyKey, *diff);
    gMultiEventStatsText = 0;
    // Deleted through the base class, as in retail: it tests the pointer once, a FixedSimpleArray would test it twice.
    delete gEventUnlockList;
    gEventUnlockList = 0;
    if (r == -1) {
        return 0;
    }
    return 1;
}

}  // extern "C"

inline void EvPicker::Select(s32 track, s32 eve) {
    for (int i = 0; i < count; i++) {
        if (track == ents[i].track && eve == ents[i].eve) {
            cur = i;
            return;
        }
    }
}



// The event's index within its track, or -1.
static inline int EveIndex(EventInfo* event) {
    int n = GetTrack(event->track)->events;
    for (int k = 0; k < n; k++) {
        if (event == FindTrackEvent(event->track, k)) {
            return k;
        }
    }
    return -1;
}

// Fills the course list with the events at tracks in environment env.
static inline EvPair& PairAtByte(EvPairs* pairs, int offset) { return *(EvPair*)((u8*)pairs->data + offset); }

inline void EvPicker::SetEnv(EvPairs** pairs, const char* env_) {
    int i;
    EventInfo* ev;
    int offset;
    int j;
    env = env_;
    cur = 0;
    count = 0;
    i = 0;
    offset = 0;
    for (; i < (*pairs)->count; offset += sizeof(EvPair), ++i) {
        if (!strcasecmp(GetTrackEnviron(PairAtByte(*pairs, offset).track), env)) {
            ev = PairAtByte(*pairs, offset).ev;
            ents[count].track = ev->track;
            ents[count].eve = EveIndex(ev);
            j = FindPathEvent(*gEventUnlockList, ev->id);
            if (gMultiEventTesting && j >= 0) {
                ents[count].name = gEventUnlockList->data[j].bracket;
            } else {
                ents[count].name = EventFriendlyName((u8*)ev);
            }
            count++;
        }
    }
}

extern "C" {

int CompareStrings(const char** a, const char** b) { return strcasecmp(*a, *b); }

int ChooseSingleRaceEvent(s32* track, s32* eve, s32* diff) { return ChooseMultiplayerEvent(track, eve, diff, 0); }

}  // extern "C"




extern "C" {
int ChooseMultiplayerCourse(s32* key, const PathEventList* list);

// Multiplayer event choice: starts from the remembered track/event, runs the pickers and remembers the
// result. Returns 0 when backed out.
int ProcessMultiplayerEventChoice(s32* track, s32* eve, s32* extra) {
    *track = -1;
    *eve = 0;
    *extra = 0;
    SyncOptionInt(0, gLastMpEveKey, track);
    SyncOptionInt(0, gLastMpEventCountKey, eve);
    FixedSimpleArray<PathEvent, 0x80> list;
    BuildPathEventList(&list);
    s32 key = -1;
    if (*track >= 0 && *track < GetNumTracks()) {
        TrackInfo* t = GetTrack(*track);
        if (*eve >= 0 && *eve < t->events) {
            s32 id = FindTrackEvent(*track, *eve)->id;
            if (FindPathEvent(list, id) >= 0) {
                key = id;
            }
        }
    }
    if (ChooseMultiplayerCourse(&key, &list)) {
        *track = GetEvent(key)->track;
        *eve = -1;
        int k = GetTrack(*track)->events;
        while (k-- > 0) {
            if (key == FindTrackEvent(*track, k)->id) {
                *eve = k;
                break;
            }
        }
        SetOptionInt(0, gLastMpEveKey, *track);
        SetOptionInt(0, gLastMpEventCountKey, *eve);
        return 1;
    }
    return 0;
}

int ExitIfControllerMissing(s32* result) {
    if (AreFirstTwoControllersConnected() == 0) {
        *result = -1;
        return 1;
    }
    return 0;
}


// Location menu: on a choice stores the location name in *sel and returns 1.
int SelectLocationMenu(const char** sel, PathEventList* list) {
    if (!AreFirstTwoControllersConnected()) {
        return 0;
    }
    CountryScreen screen(list);
    screen.Select(*sel);
    MenuItem items[] = {
        MenuItem("__first", 5, &screen, 0, 0),
        MenuItem("#country_1", screen.Name(0)),
        MenuItem("#country_1", 0, 0, 1, 0),
        MenuItem("#country_2", screen.Name(1)),
        MenuItem("#country_2", 0, 0, 2, 0),
        MenuItem("#country_3", screen.Name(2)),
        MenuItem("#country_3", 0, 0, 3, 0),
        MenuItem("#country_4", screen.Name(3)),
        MenuItem("#country_4", 0, 0, 4, 0),
        MenuItem("#country_5", screen.Name(4)),
        MenuItem("#country_5", 0, 0, 5, 0),
        MenuItem("#country_6", screen.Name(5)),
        MenuItem("#country_6", 0, 0, 6, 0),
        MenuItem("#country_7", screen.Name(6)),
        MenuItem("#country_7", 0, 0, 7, 0),
        MenuItem("#cup_1", screen.Cup(0)),
        MenuItem("#course_1", screen.Course(0)),
        MenuItem("#lock_1", 2, screen.Lock(0), 0, 0),
        MenuItem("#cup_2", screen.Cup(1)),
        MenuItem("#course_2", screen.Course(1)),
        MenuItem("#lock_2", 2, screen.Lock(1), 0, 0),
        MenuItem("#cup_3", screen.Cup(2)),
        MenuItem("#course_3", screen.Course(2)),
        MenuItem("#lock_3", 2, screen.Lock(2), 0, 0),
        MenuItem("#cup_4", screen.Cup(3)),
        MenuItem("#course_4", screen.Course(3)),
        MenuItem("#lock_4", 2, screen.Lock(3), 0, 0),
        MenuItem("#cup_5", screen.Cup(4)),
        MenuItem("#course_5", screen.Course(4)),
        MenuItem("#lock_5", 2, screen.Lock(4), 0, 0),
        MenuItem(kKeyEscape, -1),
        sMenuEnd,
    };
    MenuDesc desc = {"multi_country.lyt", 0, (int (*)(int*))ExitIfControllerMissing, 0, 0};
    desc.items = items;
    int r = UIDoMappedDialog(&desc, -999, -999, 1);
    if (r != -1) {
        *sel = screen.Name(r - 1);
        return 1;
    }
    return 0;
}


// Course menu of location sel; on a choice stores the event in *key and returns 1.
int DisplayCourseSelectionMenu(s32* key, const char* sel, PathEventList* list) {
    if (!AreFirstTwoControllersConnected()) {
        return 0;
    }
    CourseScreen screen(sel, list);
    screen.Select(*key);
    MenuItem items[] = {
        MenuItem("__first", 5, &screen, 0, 0),
        MenuItem("#course_1", screen.CourseName(0)),
        MenuItem("#course_1", 0, 0, screen.CourseId(0), 0),
        MenuItem("#course_2", screen.CourseName(1)),
        MenuItem("#course_2", 0, 0, screen.CourseId(1), 0),
        MenuItem("#course_3", screen.CourseName(2)),
        MenuItem("#course_3", 0, 0, screen.CourseId(2), 0),
        MenuItem("#course_4", screen.CourseName(3)),
        MenuItem("#course_4", 0, 0, screen.CourseId(3), 0),
        MenuItem("#course_5", screen.CourseName(4)),
        MenuItem("#course_5", 0, 0, screen.CourseId(4), 0),
        MenuItem("#trackmap", 0x12, screen.Tex(), 0, 0),
        MenuItem("#trackmap", 2, screen.IdPtr(), 0, 0),
        MenuItem("#course_name", screen.Name()),
        MenuItem(kKeyEscape, -1),
        sMenuEnd,
    };
    MenuDesc desc = {"multi_course.lyt", 0, (int (*)(int*))ExitIfControllerMissing, 0, 0};
    desc.items = items;
    int r = UIDoMappedDialog(&desc, -999, -999, 1);
    if (r != -1) {
        *key = r;
        return 1;
    }
    return 0;
}

int IsFirstLayout(void);

int ChooseMultiplayerCourse(s32* key, const PathEventList* list) {
    int i = FindPathEvent(*list, *key);
    const char* sel = i >= 0 ? list->data[i].track : 0;
    if (IsFirstLayout()) {
        gMultiCourseChosen = 0;
    }
    while (gMultiCourseChosen || SelectLocationMenu(&sel, (PathEventList*)list)) {
        gMultiCourseChosen = 0;
        if (DisplayCourseSelectionMenu(key, sel, (PathEventList*)list)) {
            gMultiCourseChosen = 1;
            break;
        }
    }
    return gMultiCourseChosen;
}

const char* LoadCareerEventTexture(int event_id) {
    const char* name = ((VN*)GetEvent(event_id)->node)->v14("name");
    const char* prefix = "career_";
    if (!strncmp(name, prefix, strlen(prefix))) {
        name += strlen(prefix);
    }
    SafeSprintf(gCareerEventTextureName, 0x21, "/%s.tex", name);
    return gCareerEventTextureName;
}

int CompareGroupEntries(const GroupEntry* a, const GroupEntry* b) {
    u8 fa = a->flag;
    if (fa && !b->flag) {
        return 1;
    }
    if (b->flag && !fa) {
        return -1;
    }
    return strcasecmp(a->name, b->name);
}


}  // extern "C"

static inline PathEvent* EventAt(CountryScreen* screen, int i) { return &screen->list->data[i]; }

// Fills the five course rows of the selected location.
void CountryScreen::Refresh(void) {
    PathEvent* e;
    const char* group;
    int i;
    int k;
    sel = UIGetMenuIndex();
    group = groups.data[sel].name;
    memset(slots, 0, 5 * sizeof(CourseSlot));
    for (k = 0; k < 5; k++) {
        slots[k].open = 1;
    }
    for (i = 0; i < list->count; i++) {
        e = EventAt(this, i);
        if (!strcasecmp(group, e->track)) {
            CourseSlot* c = &slots[e->index];
            SafeStrCopy(c->name, e->bracket, 50);
            if (e->unlocked) {
                SafeStrCopy(c->name2, e->name, 50);
                c->open = 1;
            } else {
                const char* locked = GetLocalizedString("UIMulti:LOCKED_COURSE_NAME");
                SafeStrCopy(c->name2, locked, 50);
                c->open = 0;
            }
        }
    }
}

extern "C" int CompareGroupEntries(const GroupEntry* a, const GroupEntry* b);

CountryScreen::CountryScreen(PathEventList* events) {
    list = events;
    anyNew = 0;
    for (int i = 0; i < events->count; i++) {
        PathEvent* e = events->At(i);
        int isNew = 1;
        int j;
        for (j = 0; j < groups.Count(); j++) {
            if (!e->unlocked || !strcasecmp(groups.data[j].name, e->track)) {
                isNew = 0;
            }
        }
        if (isNew) {
            GroupEntry* g = groups.Add();
            g->name = e->track;
            g->flag = e->gated;
        }
        if (e->unlocked && e->gated) {
            anyNew = 1;
        }
    }
    SortArray(groups.data, groups.count, sizeof(GroupEntry), (int (*)(u8*, u8*))CompareGroupEntries);
    memset(slots, 0, 0x208);
    sel = -1;
}

void CountryScreen::Select(const char* name) {
    sel = 0;
    if (name) {
        for (int i = 0; i < groups.count; i++) {
            if (!strcasecmp(groups.data[i].name, name)) {
                sel = i;
            }
        }
    }
}

const char* CountryScreen::Name(int i) {
    if (i < groups.count) {
        return groups.data[i].name;
    }
    return "";
}

char* CountryScreen::Course(int i) { return slots[i].name2; }

char* CountryScreen::Cup(int i) { return slots[i].name; }

s32* CountryScreen::Lock(int i) { return &slots[i].open; }

void CountryScreen::Enter(void) {
    UISetMenuIndex(sel);
    for (int i = groups.count; i < groups.cap; i++) {
        UIHideGroup(i + 1);
    }
    if (!anyNew) {
        UIHideGroup(10);
    } else {
        UIShowGroup(10);
    }
    Refresh();
}

void CountryScreen::Update(void) { Refresh(); }

void CourseScreen::Refresh(void) {
    sel = UIGetMenuIndex();
    SafeStrCopy(name, events.data[sel]->name, 50);
    id = events.data[sel]->id;
}

static inline void AddIfInGroup(const char* group, PathEvent* e, CourseScreen* s) {
    if (!strcasecmp(group, e->track)) {
        s->events.Push(e);
        s->tex.Add(e->id, LoadCareerEventTexture(e->id));
    }
}

CourseScreen::CourseScreen(const char* group, PathEventList* l) : tex(10, 0) {
    PathEvent* e;
    int i;
    for (i = 0; i < l->count; i++) {
        AddIfInGroup(group, &l->data[i], this);
    }
    name[0] = 0;
    id = -1;
    sel = -1;
}

void CourseScreen::Select(s32 id_) {
    sel = -1;
    for (int i = 0; i < events.count; i++) {
        if (id_ == events.data[i]->id) {
            sel = i;
        }
    }
}

char* CourseScreen::Name(void) { return name; }

const char* CourseScreen::CourseName(int i) {
    if (i < events.count) {
        return events.data[i]->bracket;
    }
    return "";
}

s32 CourseScreen::CourseId(int i) {
    if (i < events.count) {
        return events.data[i]->id;
    }
    return -1;
}

DynoTex* CourseScreen::Tex(void) { return &tex; }

s32* CourseScreen::IdPtr(void) { return &id; }

void CourseScreen::Enter(void) {
    UISetMenuIndex(sel);
    for (int i = 0; i < events.cap; i++) {
        if (i < events.count) {
            if (!events.data[i]->unlocked) {
                UIDisableGroup(i + 1);
            }
        } else {
            UIHideGroup(i + 1);
        }
    }
}

void CourseScreen::Update(void) { Refresh(); }
