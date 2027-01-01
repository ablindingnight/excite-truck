// Unused: an old records browser and its seven-row statistics table. RunOptionsScreen has no caller and
// mstats.lyt is absent. The table's other user is the Single Race menu behind the hidden DEBUG TRACK button.
// 1. The browser would group tracks with named events by environment. Left and Right would switch lists,
//    Up and Down wrap within one. Changing tracks would select the first matching event.
// 2. Both users would show the current profile's values at difficulty zero, or "Not set!" for an unset entry.
// See recscreen.cpp for Records and the Excite Race and Challenge records boxes.
// Talks to: uioptions, multievt, stats, eve, race, ident, uitable.
#include <string.h>
#include "game/common.h"
#include "game/mstats.h"
#include "game/popwarn.h"
#include "game/stats.h"
#include "game/eve.h"
#include "game/race.h"
#include "game/ident.h"
#include "game/uianime.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gamedb.h"


#include "game/statistic.h"



#include "game/uitable.h"

#include "game/statstable.h"

#include "game/menustate.h"
#include "game/keycode.h"

class RecordsState : public UICustomControl {
public:
    RecordsState(void);
    virtual ~RecordsState(void);
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int k);

    int focus;            // offset 0x18: 0 = tracks, 1 = events
    // Rows: one per environment with a named event: a track's display name, with the environment in column 1.
    UITable tracks;     // offset 0x1C
    int trackSel;         // offset 0x4C
    // Set when the track selection changes: rebuild the event list.
    u8 tracksDirty;       // offset 0x50
    // Rows: the event type's display name, with its type name in column 1.
    UITable events;     // offset 0x54
    int eventSel;         // offset 0x84
    // Set when the event selection changes: reload its records.
    u8 eventsDirty;       // offset 0x88
    // The event id of each row of events.
    s32 eventIds[0x40];   // offset 0x8C
    StatsTable stats;     // offset 0x18C
};


static const int gTrackRecordsWidths[2] = {32, 32};
static const int gEventRecordsWidths[2] = {32, 20};
static const int gStatsTableWidths[2] = {20, 20};


// Unused: see top. In career mode this would swap in career events until Back, then restore arcade events.
void ShowStatsMenu(void) {
    if (IsCareerModeActive()) {
        UnloadEves();
        LoadCareerEves();
    }
    RecordsState state;
    MenuItem items[] = {
        MenuItem(NULL, UIMAP_CONTROL, &state, 0, 0),
        MenuItem("track", 13, &state.tracks, 0, 0),
        MenuItem("event", 13, &state.events, 0, 0),
        MenuItem("record", 13, &state.stats, 0, 0),
        MenuItem("value", 13, &state.stats, 1, 0),
        CaptionItem("#profile_name", IdentGetSlotName(IdentGetCurrentSlot()), 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(UiAnimeTick),
        sMenuEnd,
    };
    MenuDesc desc = {"mstats.lyt", items, NULL, 0, 0};
    while (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) != kUIDialogBack) {
    }
    if (IsCareerModeActive()) {
        UnloadEves();
        LoadArcadeEves();
    }
}

// Sets up two-column tables for 40 tracks and 64 events in the unused mstats menu.
RecordsState::RecordsState(void) : tracks(40, 2, gTrackRecordsWidths), events(64, 2, gEventRecordsWidths) {}

// Empty destructor for the unused records menu. Its three tables free their own storage.
RecordsState::~RecordsState(void) {}

// Lists one row for each environment that has a track with a named event (the track's friendly name and its
// environment), and selects the first.
void RecordsState::Enter(void) {
    int row;
    Track* track;
    int found;
    int t;
    int e;
    const char* env;
    int listed;
    int i;
    focus = 0;
    for (t = 0; t < GetNumTracks(); t++) {
        track = GetTrack(t);
        found = 0;
        for (e = 0; !found && e < track->events; e++) {
            if (FindTrackEvent(t, e)->node->Has("name")) {
                found = 1;
            }
        }
        if (found) {
            env = GetTrackEnviron(track->name);
            listed = 0;
            for (i = 0; !listed && i < tracks.used; i++) {
                if (strcasecmp(env, tracks.Get(i, 1, 0)) == 0) {
                    listed = 1;
                }
            }
            if (!listed) {
                row = tracks.used;
                tracks.Set(row, 1, env, 0);
                tracks.Set(row, 0, GetTrackFriendlyName(track->name), 0);
            }
        }
    }
    trackSel = 0;
    tracks.Set(trackSel, 0, tracks.Get(trackSel, 0, 0), 1);
    tracksDirty = 1;
}

// Adds the two event type names and ID for RecordsState::Update only when
// the track environment matches the selection, ignoring case.
static inline void AddEventRow(RecordsState* s, EventInfo* ev, const char* env) {
    if (strcasecmp(GetTrackEnviron(ev->node->GetString("track", GetTrack(ev->track)->name)), env) == 0) {
        int row = s->events.used;
        s->events.Set(row, 0, GetEventTypeDisplayName(ev->type), 0);
        s->events.Set(row, 1, GetEventTypeName(ev->type), 0);
        s->eventIds[row] = ev->id;
    }
}

// When the track changed, lists the named events of the selected track's environment; when the event changed, shows
// its statistics (or clears them). Then marks the selected rows, with 1 on the focused list and 2 on the other.
void RecordsState::Update(void) {
    EventInfo* ev;
    const char* env;
    int i;
    if (tracksDirty) {
        env = tracks.Get(trackSel, 1, 0);
        events.Clear();
        for (i = 0; i < GetNumEvents(); i++) {
            ev = GetEvent(i);
            if (ev->node->Has("name")) {
                AddEventRow(this, ev, env);
            }
        }
        eventSel = 0;
        eventsDirty = 1;
        tracksDirty = 0;
    }
    if (eventsDirty) {
        if (events.used > 0) {
            stats.Show(eventIds[eventSel]);
        } else {
            stats.Clear();
        }
        eventsDirty = 0;
    }
    tracks.Set(trackSel, 0, tracks.Get(trackSel, 0, 0), focus == 0 ? 1 : 2);
    if (events.used > 0) {
        events.Set(eventSel, 0, events.Get(eventSel, 0, 0), focus == 1 ? 1 : 2);
    }
}

static void Wrap(int* v, int delta, int n);

// Left and right move the focus between the lists (right only when there are events); up and down move the focused
// list's selection, wrapping around.
int RecordsState::Key(int k) {
    u32 key = k;
    switch (key) {
    case kKeyLeft:
        if (focus == 1) {
            focus = 0;
        }
        break;
    case kKeyRight:
        if (focus == 0 && events.used > 0) {
            focus = 1;
        }
        break;
    case kKeyUp:
    case kKeyDown:
        switch (focus) {
        case 0:
            tracks.Set(trackSel, 0, tracks.Get(trackSel, 0, 0), 0);
            Wrap(&trackSel, key == kKeyDown ? 1 : -1, tracks.Rows());
            tracksDirty = 1;
            break;
        case 1:
            events.Set(eventSel, 0, events.Get(eventSel, 0, 0), 0);
            Wrap(&eventSel, key == kKeyDown ? 1 : -1, events.Rows());
            eventsDirty = 1;
            break;
        }
        break;
    default:
        return 0;
    }
    return 1;
}

// Wraps a one-row move by the focused table's row count in the unused records dialog.
static void Wrap(int* v, int delta, int n) { *v = (*v + (n + delta)) % n; }

// Unused: both screens ask for statistic indices 1 through 7 at difficulty zero, ignoring default values.
void StatsTable::Refresh(void) {
    Clear();
    for (int i = 0; i < 7; i++) {
        u32 type = StatsGetTypeFromIndex(i + 1);
        Set(i, 0, StatsGetLabel(type), 0);
        Statistic stat(IdentGetCurrentSlot(), type, event, 0);
        if (stat.HasValue()) {
            char buf[20];
            Set(i, 1, stat.Format(buf, 20), 0);
        } else {
            Set(i, 1, "Not set!", 0);
        }
    }
}

// Builds seven rows of stat labels and values for two unused screens, old records and debug event selection.
StatsTable::StatsTable(void) : UITable(7, 2, gStatsTableWidths) {}

// Stores the event id and rebuilds the stats table for that event.
void StatsTable::Show(s32 event) {
    this->event = event;
    Refresh();
}
