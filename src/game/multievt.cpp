// In Versus, two players choose a location and then a course before choosing trucks.
// 1. Keep Wii Remotes 1 and 2 connected. If either disconnects, the game exits course
//    selection. Press Back on the course list to return to locations, or Back on the
//    location list to leave course selection.
// 2. Combine courses from all three sets of race cups. A course is available if both
//    the course and its cup are open together in at least one set. Highlight a location
//    to see its cups and which courses are locked. Choose a location to see the course
//    list, where locked courses are disabled and the highlight shows a course name and map.
// 3. Highlight the last saved course if still listed. Save a new course only on
//    confirmation. Backing out of truck selection returns to the course list.
//    Entering Versus afresh starts with locations.
// Unused: the hidden DEBUG TRACK button would open Single Race with a location preview
// movie, event records and a difficulty choice. A separate test menu would offer only
// unlocked Excite Race events. Versus uses neither menu.
// Talks to: gamedo, mroll, eventpath, eve, race, options, uiapi, mstats and gart.
#include "game/multievt.h"
#include "game/pathevent.h"
#include "game/common.h"
#include "game/mroll.h"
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


// last_mp_eve holds the track index; last_mp_event_count the event's index within that track. The Single Race
// and Versus menus share them; last_mp_difficulty is the Single Race menu's alone.
const char* gLastMpEventCountKey = "last_mp_event_count";
const char* gLastMpEveKey = "last_mp_eve";
const char* gLastMpDifficultyKey = "last_mp_difficulty";

// A set of named textures, one of which is drawn at a time (gart.cpp).
#include "game/dynotex.h"

// The course stats table (mstats.cpp).
#include "game/statstable.h"
#include "game/eventtype.h"
#include "game/mathutil.h"
#include "game/keycode.h"
#include "game/sortwrap.h"

struct DifficultyName {
    s32 id;
    const char* name;
};

int ChooseMultiplayerEvent(s32* track, s32* eve, s32* diff, int testing);


// The difficulty names and ids of the Single Race difficulty row (DiffPicker).
extern const DifficultyName gMultiDifficultyNames[3] = {{0, "Easy"}, {1, "Medium"}, {2, "Hard"}};

char gCareerEventTextureName[0x24];
PathEventList* gEventUnlockList;
u8 gMultiEventTesting;
u8 gUseSoloRace;
char* gMultiEventTitleText;
u8 gMultiCourseChosen;
s32 gMultiEventMenuIndex = -1;

// ChooseMultiplayerEvent's testing-mode filter: whether event is a kEventExcite event marked unlocked in
// gEventUnlockList; track is ignored. ChooseMultiplayerEvent's only caller passes testing 0, so it is not used.
int CheckTrackUnlock(EventInfo* event, const char* track) {
    u32 ok = event->type == kEventExcite;
    if (ok) {
        ok = gEventUnlockList->Find(event->id) != -1;
    }
    if (ok) {
        ok = gEventUnlockList->data[gEventUnlockList->Find(event->id)].unlocked;
    }
    return ok;
}

// Accepts every event and track pair for the hidden single race picker.
int AllowAnyTrack(EventInfo* ev, const char* track) { return 1; }


struct EvPair {
    const char* track;  // offset 0x0
    EventInfo* ev;      // offset 0x4
};

// The event/track pairs the pickers choose from.
typedef DynamicSimpleArray<EvPair> EvPairs;


// Owns the event pairs for one menu run.
struct EvPairsRef {
    // Unused constructor taking ownership of a pair list. The hidden picker uses the allocating overload.
    EvPairsRef(EvPairs* q) : p(q) {}
    // The default form allocates the pairs; "ci-list" is its allocation tag.
    EvPairsRef(void) : p(new ("ci-list") EvPairs(GetNumEvents())) {}
    // Deletes the event pair array object and clears the stored pointer.
    ~EvPairsRef(void) {
        delete p;
        p = 0;
    }
    EvPairs* p;
};

// Unused in the US game: the pickers down to CourseTex serve the Single Race menu behind the hidden button.
// One course row of the picker.
struct EvPick {
    // The event as its track's number and its index within that track.
    s32 track;         // offset 0x0
    s32 eve;           // offset 0x4
    const char* name;  // offset 0x8
};

int CompareStrings(const char** a, const char** b);

// The name an event is listed under.
inline const char* EventFriendlyName(EventInfo* event) {
    return event->node->GetString("friendly_name", GetEventDisplayName(event->id));
}

// The event's index within its track, or -1.
inline int EventInfo::IndexInTrack(void) {
    int n = GetTrack(track)->events;
    for (int k = 0; k < n; k++) {
        if (this == FindTrackEvent(track, k)) {
            return k;
        }
    }
    return -1;
}

// The preview movie of a track environment.
inline void MoviePath(char* buf, const char* env) { SafeSprintf(buf, 0x20, "%s/race.%s", env, "m2v"); }

// Unused helper for the hidden picker. Would fetch a pair by byte offset while filtering by environment.
static inline EvPair& PairAtByte(EvPairs* pairs, int offset) { return *(EvPair*)((u8*)pairs->data + offset); }

// Event picker page: the courses of the chosen location.
class EvPicker : public MenuWidget {
public:
    // Unused event picker constructor. Sets f18 to -1 and leaves the index and count for SetEnv.
    EvPicker(void) { f18 = -1; }
    // Restores f18 to -1 and clears the event picker's selection index and environment pointer.
    virtual ~EvPicker(void) {
        f18 = -1;
        cur = 0;
        env = 0;
    }
    // The hidden debug picker would return the current event's friendly name with testing off.
    virtual const char* Current(void) { return ents[cur].name; }
    // Moves to the previous event, wrapping index zero to the last entry when the list is nonempty.
    virtual void Prev(void) {
        s32 n = count;
        cur = (n + cur - 1) % n;
    }
    // Unused event picker step. Would advance on Right and wrap modulo the event count, which must be positive.
    virtual void Next(void) { cur = (cur + 1) % count; }
    // Fills the course list with the events at tracks in environment env.
    virtual void SetEnv(EvPairs** pairs, const char* env_) {  // 0x30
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
                ents[count].eve = ev->IndexInTrack();
                j = gEventUnlockList->Find(ev->id);
                if (gMultiEventTesting && j >= 0) {
                    ents[count].name = gEventUnlockList->data[j].bracket;
                } else {
                    ents[count].name = EventFriendlyName(ev);
                }
                count++;
            }
        }
    }
    // Restores LocPicker's track and event selection at the first matching pair, leaving it unchanged on a miss.
    virtual void Select(s32 track, s32 eve) {  // 0x34
        for (int i = 0; i < count; i++) {
            if (track == ents[i].track && eve == ents[i].eve) {
                cur = i;
                return;
            }
        }
    }
    // Supplies the selected track and event to StatsPage and CourseTex, also returning the track ID.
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
    // Set to -1 and never read.
    s32 f18;           // offset 0x18
    const char* env;   // offset 0x1C
    // The rows for env; the 64 is not checked.
    EvPick ents[64];   // offset 0x20
};


// Location picker page: one row per track environment.
struct LocEntry {
    const char* name;  // offset 0x0, friendly name
    const char* env;   // offset 0x4
};

class LocPicker : public MenuWidget {
public:
    // Builds the whole page of the selected location.
    LocPicker(EvPairs** p, EvPicker* e, s32 lastTrack, s32 lastEve) {
        pairs = p;
        events = e;
        cur = 0;
        // One row per track environment of the pairs.
        list.count = 0;
        for (int i = 0; i < (*pairs)->count; i++) {
            const char* name = (*pairs)->data[i].track;
            const char* env = GetTrackEnviron(name);
            int found = 0;
            for (int j = 0; j < list.count; j++) {
                if (!strcasecmp(list[j].env, env)) {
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
        SortArray(list.data, list.count, sizeof(LocEntry), (int (*)(const void*, const void*))CompareStrings);
        if (lastTrack >= 0 && lastTrack < GetNumTracks()) {
            const char* env = GetTrackEnviron(GetTrack(lastTrack)->name);
            for (int j = 0; j < list.count; j++) {
                if (!strcasecmp(env, list[j].env)) {
                    cur = j;
                    break;
                }
            }
        }
        events->SetEnv(pairs, list[cur].env);
        e->Select(lastTrack, lastEve);
        MoviePath(movie, list[cur].env);
    }
    // Unused debug track menu. Resets the local location index at destruction.
    virtual ~LocPicker(void) { cur = 0; }
    // Unused debug track menu. Returns the friendly name of the selected location for the track selector.
    virtual const char* Current(void) { return list[cur].name; }
    // Moves back one location with wraparound, rebuilds its event list and updates the movie path.
    virtual void Prev(void) {
        cur = (list.count + cur - 1) % list.count;
        events->SetEnv(pairs, list[cur].env);
        MoviePath(movie, list[cur].env);
    }
    // Advances one location with wraparound, rebuilds its event list and updates the movie path.
    virtual void Next(void) {
        cur = (cur + 1) % list.count;
        events->SetEnv(pairs, list[cur].env);
        MoviePath(movie, list[cur].env);
    }

    FixedSimpleArray<LocEntry, 0x20> list;  // offset 0x10
    s32 cur;                        // offset 0x11C
    EvPairs** pairs;                // offset 0x120
    EvPicker* events;               // offset 0x124
    // The selected location's movie, shown by "#track_movie".
    char movie[0x20];               // offset 0x128
};

// Difficulty picker page.
class DiffPicker : public MenuWidget {
public:
    // The picker starts on the first row with the requested difficulty
    // ID, or on row zero if none of the three IDs matches.
    DiffPicker(s32 difficulty) {
        cur = 0;
        for (int i = 0; i < 3; i++) {
            if (difficulty == gMultiDifficultyNames[i].id) {
                cur = i;
                break;
            }
        }
    }
    // Unused debug track menu. Adds no cleanup after the chosen difficulty ID is saved.
    virtual ~DiffPicker(void) {}
    // Moves the difficulty index back by one and stops at zero.
    virtual void Prev(void) {
        s32 v = cur - 1;
        cur = MaxI(v, 0);
    }
    // Advances the difficulty index by one without going past 2.
    virtual void Next(void) {
        s32 v = cur + 1;
        cur = v > 2 ? 2 : v;
    }
    // Unused debug track menu. Supplies Easy, Medium or Hard for the AI strength selector.
    virtual const char* Current(void) { return gMultiDifficultyNames[cur].name; }

    // 0 Easy, 1 Medium, 2 Hard.
    s32 cur;  // offset 0x10
};

// Stats page: the StatsTable of the chosen course.
class StatsPage : public StatsTable, public UICustomControl {
public:
    EvPicker* picker;  // offset 0x4C
    // Unused debug track menu. Borrows the event picker so the stats page can look up the selected event ID.
    StatsPage(EvPicker* p) { picker = p; }
    // Unused debug track menu. Leaves the borrowed event picker to go out of scope after the stats page.
    virtual ~StatsPage(void) {}
    // Looks up the enabled event selected by the picker and passes its ID to Show.
    virtual void Update(void) {
        s32 a;
        s32 b;
        picker->Get(&a, &b);
        Show(FindTrackEvent(a, b)->id);
    }
};

// Course picture page: a DynoTex of the career path events' pictures, showing the chosen event's picture and
// name (#trackmap, #course_name). Only multi_evt.lyt has those elements; track1.lyt has neither, so in Single
// Race the pictures are loaded and never shown.
class CourseTex : public DynoTex, public UICustomControl {
public:
    // ChooseMultiplayerEvent registers one preview texture per unlocked event,
    // stripping any leading "career_" prefix from the event name.
    CourseTex(const PathEventList* unlocks) : DynoTex(unlocks->count, 0) {
        for (int i = 0; i < unlocks->count; i++) {
            char buf[0x21];
            const char* name = GetEvent(unlocks->data[i].id)->node->GetValue("name");
            const char* const prefix = "career_";
            if (!strncmp(name, prefix, strlen(prefix))) {
                name += strlen(prefix);
            }
            SafeSprintf(buf, 0x21, "/%s.tex", name);
            Add(unlocks->data[i].id, buf);
        }
    }
    // Unused debug track menu. Adds no cleanup to the local course texture and control bases.
    virtual ~CourseTex(void) {}
    // Unused debug track menu. Copies the event ID and friendly name on entry. track1.lyt has no map widget.
    virtual void Enter(void) { Pick(); }
    // Unused debug track menu. Reads the event picker again on each update, even if the selection stayed put.
    virtual void Update(void) { Pick(); }
    // Takes the chosen course from the event picker.
    void Pick(void) {
        EvPicker* c = picker;
        if (c) {
            s32 track;
            s32 eve;
            c->Get(&track, &eve);
            EventInfo* ev = FindTrackEvent(track, eve);
            id = ev->id;
            const char* name_ = ev->node->GetValue("friendly_name");
            SafeStrCopy(name, name_, 100);
        } else {
            id = -1;
            name[0] = 0;
        }
    }

    EvPicker* picker;  // offset 0x30
    // The chosen event's id for "#trackmap", -1 none; name is its "friendly_name".
    s32 id;            // offset 0x34
    char name[100];    // offset 0x38
};

// One course row on the course list.
struct CourseSlot {
    char cup[50];     // offset 0x0
    char course[50];  // offset 0x32
    // 0 when the course is locked (course then holds the LOCKED_COURSE_NAME text), else 1.
    s32 open;        // offset 0x64
};

// One location on the location list.
struct GroupEntry {
    const char* name;  // offset 0x0
    // The bracket has a "minimum_difficulty" above the first; such locations sort last.
    u8 gated;          // offset 0x4
    u8 pad5[0x3];
};

// Location (country) screen of the multiplayer course choice ("multi_country.lyt").
class CountryScreen : public UICustomControl {
public:
    CountryScreen(PathEventList* events);
    // Adds no cleanup when the location dialog returns. The caller retains the event list.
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
    // Course rows of the selected location, by the bracket's place in its path.
    CourseSlot slots[5];              // offset 0x78
    // Highlighted location, -1 until Select.
    s32 sel;                          // offset 0x280
    // An unlocked event is gated (see GroupEntry); UI group 10 is shown only then.
    u8 anyNew;                        // offset 0x284
};

// Course screen of one location ("multi_course.lyt").
class CourseScreen : public UICustomControl {
public:
    CourseScreen(const char* group, PathEventList* l);
    // Adds no cleanup to the course screen's event array and map texture collection at dialog exit.
    virtual ~CourseScreen(void) {}
    virtual void Enter(void);
    virtual void Update(void);
    void Refresh(void);
    void Select(s32 id_);
    char* Name(void);
    const char* CupName(int i);
    s32 CourseId(int i);
    DynoTex* Tex(void);
    s32* IdPtr(void);

    FixedSimpleArray<PathEvent*, 10> events;  // offset 0x18
    DynoTex tex;                    // offset 0x4C
    // The highlighted course's name and id.
    char name[50];                  // offset 0x64
    s32 id;                         // offset 0x98
    s32 sel;                        // offset 0x9C
};

// Unused reconstruction for the retained message about testing outside Single Race.
void MultiEvtTestingCheck(void) {
    if (!AreFirstTwoControllersConnected()) {
        GamePanic("Testing mode only allowed from Single Race path");
    }
}

// Poll of ChooseMultiplayerEvent's dialog: puts the focused row's title (such as "Select Location") in #title; in
// testing mode it backs out (-1) when one of the first two controllers is missing (no caller asks for testing).
int UpdateMultiplayerEventMenu(s32* out) {
    const char* names[3] = {"Select Location", "Select Event", "Select Difficulty"};
    const char* src = names[UIGetMenuIndex()];
    SafeStrCopy(gMultiEventTitleText, src, 0x100);
    if (gMultiEventTesting && !AreFirstTwoControllersConnected()) {
        *out = -1;
        return 1;
    }
    return 0;
}

// Unused debug track menu. Saves the focused menu index on exit for the next visit.
void SaveMultiEventMenuIndex(struct Window*) { gMultiEventMenuIndex = UIGetMenuIndex(); }

// Unused debug track menu. Requests the saved menu index on entry.
void RestoreMultiEventMenuIndex(void) { UISetMenuIndex(gMultiEventMenuIndex); }

// Unused: the hidden Single Race menu would show three rows for location, event and
// difficulty, plus the location's preview movie and the selected event's records.
// It would offer every loaded event and start with the last choices. Both confirming
// and backing out would save all three choices. Back would then cancel the selection
// and return zero. Versus shares the saved location and event.
// Unused: the separate test menu would require Wii Remotes 1 and 2 and offer only
// unlocked Excite Race events from the cups. The game never opens that menu.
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
    char titleText[0x100];
    titleText[0] = 0;
    gMultiEventTitleText = titleText;
    MenuItem items[] = {
        MenuItem(RestoreMultiEventMenuIndex),
        MenuItem(SaveMultiEventMenuIndex),
        MenuItem("#track", 0x10, 0, (MenuArg)&loc, 0),
        MenuItem("#event_count", 0x10, 0, (MenuArg)&events, 0),
        MenuItem("#ai_strength", 0x10, 0, (MenuArg)&level, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(kKeyEnter, kUIDialogOk),
        CaptionItem("#title", titleText, sizeof(titleText)),
        CaptionItem("#course_name", tex.name, 0),
        MenuItem("#trackmap", UIMAP_DYNO_TEXTURE, &tex, 0, 0),
        MenuItem("#trackmap", UIMAP_INT, &tex.id, 0, 0),
        MenuItem(0, UIMAP_CONTROL, (UICustomControl*)&tex, 0, 0),
        CaptionItem("#track_movie", loc.movie, 0x20),
        MenuItem("Stat", 0xD, &stats, 0, 0),
        MenuItem("Value", 0xD, &stats, 1, 0),
        MenuItem(0, UIMAP_CONTROL, (UICustomControl*)&stats, 0, 0),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    const char* lyt = testing ? "multi_evt.lyt" : "track1.lyt";
    MenuDesc desc = {lyt, items, (int (*)(int*))UpdateMultiplayerEventMenu, 0, 0};
    int r = UIDoMappedDialog(&desc, kUICentred, kUICentred, 3);
    *track = events.ents[events.cur].track;
    *eve = events.ents[events.cur].eve;
    *diff = gMultiDifficultyNames[level.cur].id;
    SetOptionInt(0, gLastMpEveKey, *track);
    SetOptionInt(0, gLastMpEventCountKey, *eve);
    SetOptionInt(0, gLastMpDifficultyKey, *diff);
    gMultiEventTitleText = 0;
    // gEventUnlockList is the FixedSimpleArray made above, freed as a PathEventList: its storage is inside it.
    delete gEventUnlockList;
    gEventUnlockList = 0;
    if (r == -1) {
        return 0;
    }
    return 1;
}

// Unused debug track menu. Compares location names without regard to case when sorting the location list.
int CompareStrings(const char** a, const char** b) { return strcasecmp(*a, *b); }

// Unused debug track menu. Selects track1.lyt with no two-pad check or unlock filter and restores difficulty.
int ChooseSingleRaceEvent(s32* track, s32* eve, s32* diff) { return ChooseMultiplayerEvent(track, eve, diff, 0); }

int ChooseMultiplayerCourse(s32* key, const PathEventList* list);

// The Versus course choice (RunMultiplayerEvents): starts from the remembered track and event, runs the location
// and course menus (ChooseMultiplayerCourse) and remembers the choice. *difficulty is always 0. Returns 0 when
// backed out.
int ProcessMultiplayerEventChoice(s32* track, s32* eve, s32* difficulty) {
    *track = -1;
    *eve = 0;
    *difficulty = 0;
    SyncOptionInt(0, gLastMpEveKey, track);
    SyncOptionInt(0, gLastMpEventCountKey, eve);
    FixedSimpleArray<PathEvent, 0x80> list;
    BuildPathEventList(&list);
    s32 key = -1;
    if (*track >= 0 && *track < GetNumTracks()) {
        Track* t = GetTrack(*track);
        if (*eve >= 0 && *eve < t->events) {
            s32 id = FindTrackEvent(*track, *eve)->id;
            if (list.Find(id) >= 0) {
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

// Ends the dialog with result -1 if controller 0 or 1 is missing. Otherwise keeps polling.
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
        MenuItem("__first", UIMAP_CONTROL, &screen, 0, 0),
        CaptionItem("#country_1", screen.Name(0), 0),
        MenuItem("#country_1", UIMAP_BUTTON, 0, 1, 0),
        CaptionItem("#country_2", screen.Name(1), 0),
        MenuItem("#country_2", UIMAP_BUTTON, 0, 2, 0),
        CaptionItem("#country_3", screen.Name(2), 0),
        MenuItem("#country_3", UIMAP_BUTTON, 0, 3, 0),
        CaptionItem("#country_4", screen.Name(3), 0),
        MenuItem("#country_4", UIMAP_BUTTON, 0, 4, 0),
        CaptionItem("#country_5", screen.Name(4), 0),
        MenuItem("#country_5", UIMAP_BUTTON, 0, 5, 0),
        CaptionItem("#country_6", screen.Name(5), 0),
        MenuItem("#country_6", UIMAP_BUTTON, 0, 6, 0),
        CaptionItem("#country_7", screen.Name(6), 0),
        MenuItem("#country_7", UIMAP_BUTTON, 0, 7, 0),
        CaptionItem("#cup_1", screen.Cup(0), 0),
        CaptionItem("#course_1", screen.Course(0), 0),
        MenuItem("#lock_1", UIMAP_INT, screen.Lock(0), 0, 0),
        CaptionItem("#cup_2", screen.Cup(1), 0),
        CaptionItem("#course_2", screen.Course(1), 0),
        MenuItem("#lock_2", UIMAP_INT, screen.Lock(1), 0, 0),
        CaptionItem("#cup_3", screen.Cup(2), 0),
        CaptionItem("#course_3", screen.Course(2), 0),
        MenuItem("#lock_3", UIMAP_INT, screen.Lock(2), 0, 0),
        CaptionItem("#cup_4", screen.Cup(3), 0),
        CaptionItem("#course_4", screen.Course(3), 0),
        MenuItem("#lock_4", UIMAP_INT, screen.Lock(3), 0, 0),
        CaptionItem("#cup_5", screen.Cup(4), 0),
        CaptionItem("#course_5", screen.Course(4), 0),
        MenuItem("#lock_5", UIMAP_INT, screen.Lock(4), 0, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"multi_country.lyt", items, (int (*)(int*))ExitIfControllerMissing, 0, 0};
    int r = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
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
        MenuItem("__first", UIMAP_CONTROL, &screen, 0, 0),
        CaptionItem("#course_1", screen.CupName(0), 0),
        MenuItem("#course_1", UIMAP_BUTTON, 0, screen.CourseId(0), 0),
        CaptionItem("#course_2", screen.CupName(1), 0),
        MenuItem("#course_2", UIMAP_BUTTON, 0, screen.CourseId(1), 0),
        CaptionItem("#course_3", screen.CupName(2), 0),
        MenuItem("#course_3", UIMAP_BUTTON, 0, screen.CourseId(2), 0),
        CaptionItem("#course_4", screen.CupName(3), 0),
        MenuItem("#course_4", UIMAP_BUTTON, 0, screen.CourseId(3), 0),
        CaptionItem("#course_5", screen.CupName(4), 0),
        MenuItem("#course_5", UIMAP_BUTTON, 0, screen.CourseId(4), 0),
        MenuItem("#trackmap", UIMAP_DYNO_TEXTURE, screen.Tex(), 0, 0),
        MenuItem("#trackmap", UIMAP_INT, screen.IdPtr(), 0, 0),
        CaptionItem("#course_name", screen.Name(), 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"multi_course.lyt", items, (int (*)(int*))ExitIfControllerMissing, 0, 0};
    int r = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (r != -1) {
        *key = r;
        return 1;
    }
    return 0;
}


// Runs ProcessMultiplayerEventChoice's location menu, then that location's course menu, until a course is put in *key
// (returns 1) or the location menu returns 0. After a choice, the next call opens on the courses unless IsFirstLayout.
int ChooseMultiplayerCourse(s32* key, const PathEventList* list) {
    int i = list->Find(*key);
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

// Formats an event's preview texture path into gCareerEventTextureName,
// stripping any leading "career_" prefix from its name.
const char* CareerEventTextureName(int event_id) {
    const char* name = GetEvent(event_id)->node->GetValue("name");
    const char* prefix = "career_";
    if (!strncmp(name, prefix, strlen(prefix))) {
        name += strlen(prefix);
    }
    SafeSprintf(gCareerEventTextureName, 0x21, "/%s.tex", name);
    return gCareerEventTextureName;
}

// SortArray order of CountryScreen's locations: the ones not gated first, then by name.
int CompareGroupEntries(const GroupEntry* a, const GroupEntry* b) {
    u8 fa = a->gated;
    if (fa && !b->gated) {
        return 1;
    }
    if (b->gated && !fa) {
        return -1;
    }
    return strcasecmp(a->name, b->name);
}


// Fills the five course rows of the selected location.
void CountryScreen::Refresh(void) {
    PathEvent* e;
    const char* group;
    int i;
    int k;
    sel = UIGetMenuIndex();
    group = groups[sel].name;
    memset(slots, 0, 5 * sizeof(CourseSlot));
    for (k = 0; k < 5; k++) {
        slots[k].open = 1;
    }
    for (i = 0; i < list->Count(); i++) {
        e = list->At(i);
        if (!strcasecmp(group, e->track)) {
            CourseSlot* c = &slots[e->index];
            SafeStrCopy(c->cup, e->bracket, 50);
            if (e->unlocked) {
                SafeStrCopy(c->course, e->name, 50);
                c->open = 1;
            } else {
                const char* locked = GetLocalizedString("UIMulti:LOCKED_COURSE_NAME");
                SafeStrCopy(c->course, locked, 50);
                c->open = 0;
            }
        }
    }
}

// Builds the location list from the events' tracks (the first event's, then each unlocked one not yet listed),
// sorted by CompareGroupEntries; sets anyNew if an event is unlocked and gated.
CountryScreen::CountryScreen(PathEventList* events) {
    list = events;
    anyNew = 0;
    for (int i = 0; i < events->count; i++) {
        PathEvent* e = events->At(i);
        int isNew = 1;
        int j;
        for (j = 0; j < groups.Count(); j++) {
            if (!e->unlocked || !strcasecmp(groups[j].name, e->track)) {
                isNew = 0;
            }
        }
        if (isNew) {
            GroupEntry* g = groups.Add();
            g->name = e->track;
            g->gated = e->gated;
        }
        if (e->unlocked && e->gated) {
            anyNew = 1;
        }
    }
    SortArray(groups.data, groups.count, sizeof(GroupEntry), (int (*)(const void*, const void*))CompareGroupEntries);
    memset(slots, 0, sizeof(slots));
    sel = -1;
}

// Picks the location called name (case ignored) for the menu to open on, or the first when name is 0 or not listed.
void CountryScreen::Select(const char* name) {
    sel = 0;
    if (name) {
        for (int i = 0; i < groups.count; i++) {
            if (!strcasecmp(groups[i].name, name)) {
                sel = i;
            }
        }
    }
}

// Returns the group name below groups.count and an empty string at or above it. The index must be nonnegative.
const char* CountryScreen::Name(int i) {
    if (i < groups.count) {
        return groups[i].name;
    }
    return "";
}

// Gives a course caption its slot buffer for the event name or the localized locked-course text.
char* CountryScreen::Course(int i) { return slots[i].course; }

// Gives a cup caption its slot buffer for the bracket name, even for a locked course.
char* CountryScreen::Cup(int i) { return slots[i].cup; }

// Binds a lock widget to the slot's open flag. Empty and unlocked slots read 1, locked courses read 0.
s32* CountryScreen::Lock(int i) { return &slots[i].open; }

// Opens the location menu on sel: hides UI groups count + 1 to 10, shows group 10 only when anyNew, fills course rows.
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

// Rebuilds all five course slots for the focused location, even when group 10 hides slot five.
void CountryScreen::Update(void) { Refresh(); }

// Saves the menu index and selected event ID and copies up to 49 bytes of the event name.
void CourseScreen::Refresh(void) {
    sel = UIGetMenuIndex();
    SafeStrCopy(name, events[sel]->name, 50);
    id = events[sel]->id;
}

// A case-insensitive track match adds the event. DynoTex adds its career texture only if the resource exists.
static inline void AddIfInGroup(const char* group, PathEvent* e, CourseScreen* s) {
    if (!strcasecmp(group, e->track)) {
        s->events.Push(e);
        s->tex.Add(e->id, CareerEventTextureName(e->id));
    }
}

// Collects matching events and textures for DisplayCourseSelectionMenu and starts with no selection.
CourseScreen::CourseScreen(const char* group, PathEventList* l) : tex(10, 0) {
    for (int i = 0; i < l->count; i++) {
        AddIfInGroup(group, &l->data[i], this);
    }
    name[0] = 0;
    id = -1;
    sel = -1;
}

// Selects the last event matching the ID for DisplayCourseSelectionMenu, or leaves the selection at -1.
void CourseScreen::Select(s32 id_) {
    sel = -1;
    for (int i = 0; i < events.count; i++) {
        if (id_ == events[i]->id) {
            sel = i;
        }
    }
}

// Gives the course name caption the buffer filled from the focused event.
char* CourseScreen::Name(void) { return name; }

// Returns the bracket below events.count and an empty string at or above it. The index must be nonnegative.
const char* CourseScreen::CupName(int i) {
    if (i < events.count) {
        return events[i]->bracket;
    }
    return "";
}

// Returns the event ID below the count and -1 at or above it. The caller must supply a nonnegative index.
s32 CourseScreen::CourseId(int i) {
    if (i < events.count) {
        return events[i]->id;
    }
    return -1;
}

// Supplies the track map's collection of course textures keyed by event ID.
DynoTex* CourseScreen::Tex(void) { return &tex; }

// Binds the track map to the current event ID, initially -1 until the course screen refreshes.
s32* CourseScreen::IdPtr(void) { return &id; }

// Opens the course menu on sel; disables the UI group (i + 1) of each locked course i, hides groups past the last one.
void CourseScreen::Enter(void) {
    UISetMenuIndex(sel);
    for (int i = 0; i < events.cap; i++) {
        if (i < events.count) {
            if (!events[i]->unlocked) {
                UIDisableGroup(i + 1);
            }
        } else {
            UIHideGroup(i + 1);
        }
    }
}

// Updates the course caption and map ID from the focused menu entry.
void CourseScreen::Update(void) { Refresh(); }
