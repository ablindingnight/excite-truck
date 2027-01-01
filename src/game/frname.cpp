// Stunt records screen ("tricks.lyt"): each best stunt record with where it was set ("friendly_name") and its car
// icon ("caricona.art", "caricons0.tex", ...). Called by: recscreen.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/stattype.h"
#include "game/texture.h"
#include "game/uidraw.h"
#include "game/vehchoice.h"
#include "game/uiapi.h"
#include "game/stats.h"
#include "game/eve.h"
#include "game/race.h"
#include "game/ident.h"
#include "game/valtable.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/caricontable.h"
#include "game/gamedb.h"
#include "game/menustate.h"
#include "game/frname.h"





#include "game/strcopy.h"
void* gGroupHider;  // the GroupHider state on the screen's stack, while there is one


// A record line's car icon menu state (shared layout with recscreen).
#include "game/recordicon.h"

// One stunt record line on the stunt records screen.
struct RecordLine {
    RecordLine(void);
    void FindBest(u32 type);

    // The statistic's label (StatsGetLabel).
    const char* label;     // offset 0x0
    // The best record, formatted; "-" when there is none.
    char value[0x14];      // offset 0x4
    // The record event's track name; "-" when there is none.
    const char* track;     // offset 0x18
    // The event's "friendly_name"; text shows it from its second character.
    const char* name;      // offset 0x1C
    // The place shown: "track - name", "---" when there is no record.
    char text[1000];       // offset 0x20
    // Difficulty, 0 to 2, of the record (0 when none); the other two difficulties' groups are hidden.
    s32 difficulty;        // offset 0x408
    // Car icon of the record, hidden when there is none.
    RecordIcon widget;     // offset 0x40C
};


struct CarIconTable;



#include "game/simplearray.h"
#include "game/evemode.h"
#include "game/keycode.h"
#include "game/statchoice.h"
#include "game/mathutil.h"
#include "game/statistic.h"

// The HUD groups the stunt-records screen hides, a menu state built and torn down on the screen's stack
// (gGroupHider points at it).
class GroupHider : public UICustomControl {
public:
    // Registers this control as the group hider for the stunt records screen.
    GroupHider(void) {
        gGroupHider = this;
    }
    // Clears the pointer to the stunt records screen's local group hider on exit.
    virtual ~GroupHider(void) { gGroupHider = 0; }
    virtual void Enter(void);

    // UI groups Enter hides: line + 1 + 10 * difficulty.
    FixedSimpleArray<int, 30> groups;  // offset 0x18
};


// Hides the HUD groups of the two difficulties a stunt record was not set on.
static inline void HideOtherDifficulties(int line, RecordLine* l) {
    for (int d = 0; d < 3; d++) {
        if (d != l->difficulty) {
            GroupHider* hider = (GroupHider*)gGroupHider;
            hider->groups.Push(line + 1 + d * 10);
        }
    }
}


// The stunt records screen ("tricks.lyt"): the best of five stunt stats, each with where it was set and
// the car it was set with; the difficulty columns that did not set a record are hidden.
void RunStuntRecordsScreen(void) {
    int mode = GetEveMode();
    if (mode != kEveCareer) {
        UnloadEves();
        LoadModeEves(kEveCareer);
    }
    RecordLine lines[7];
    CarIconTable::Acquire();
    for (int i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        lines[i].widget.icons = gCarIcons;
    }
    GroupHider hider;
    lines[0].FindBest(kStatJump);
    HideOtherDifficulties(0, &lines[0]);
    lines[1].FindBest(kStatDrift);
    HideOtherDifficulties(1, &lines[1]);
    lines[2].FindBest(kStatCloseCall);
    HideOtherDifficulties(2, &lines[2]);
    lines[3].FindBest(kStatAirSpin);
    HideOtherDifficulties(3, &lines[3]);
    lines[4].FindBest(kStatJumpCombo);
    HideOtherDifficulties(4, &lines[4]);
    // Bind seven rows to the menu even though only five went through FindBest.
    MenuItem items[] = {
        MenuItem(NULL, UIMAP_CONTROL, &hider, 0, 0),
        CaptionItem("stunt_name_1", lines[0].label, 0),
        CaptionItem("stunt_record_1", lines[0].value, 0),
        CaptionItem("stunt_location_1", lines[0].text, 0),
        MenuItem("car_icon_1", UIMAP_CONTROL, &lines[0].widget, 0, 0),
        CaptionItem("stunt_name_2", lines[1].label, 0),
        CaptionItem("stunt_record_2", lines[1].value, 0),
        CaptionItem("stunt_location_2", lines[1].text, 0),
        MenuItem("car_icon_2", UIMAP_CONTROL, &lines[1].widget, 0, 0),
        CaptionItem("stunt_name_3", lines[2].label, 0),
        CaptionItem("stunt_record_3", lines[2].value, 0),
        CaptionItem("stunt_location_3", lines[2].text, 0),
        MenuItem("car_icon_3", UIMAP_CONTROL, &lines[2].widget, 0, 0),
        CaptionItem("stunt_name_4", lines[3].label, 0),
        CaptionItem("stunt_record_4", lines[3].value, 0),
        CaptionItem("stunt_location_4", lines[3].text, 0),
        MenuItem("car_icon_4", UIMAP_CONTROL, &lines[3].widget, 0, 0),
        CaptionItem("stunt_name_5", lines[4].label, 0),
        CaptionItem("stunt_record_5", lines[4].value, 0),
        CaptionItem("stunt_location_5", lines[4].text, 0),
        MenuItem("car_icon_5", UIMAP_CONTROL, &lines[4].widget, 0, 0),
        CaptionItem("stunt_name_6", lines[5].label, 0),
        CaptionItem("stunt_record_6", lines[5].value, 0),
        CaptionItem("stunt_location_6", lines[5].text, 0),
        MenuItem("car_icon_6", UIMAP_CONTROL, &lines[5].widget, 0, 0),
        CaptionItem("stunt_name_7", lines[6].label, 0),
        CaptionItem("stunt_record_7", lines[6].value, 0),
        CaptionItem("stunt_location_7", lines[6].text, 0),
        MenuItem("car_icon_7", UIMAP_CONTROL, &lines[6].widget, 0, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        sMenuEnd,
    };
    MenuDesc desc = {"tricks.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    if (--gCarIconsRefCount == 0) {
        delete gCarIcons;
        gCarIcons = 0;
    }
    if (mode != kEveCareer) {
        UnloadEves();
        LoadModeEves(mode);
    }
}



// Starts a stunt record line blank with its car icon hidden; RunStuntRecordsScreen fills five of its seven lines
// (tricks.lyt has widgets for five).
RecordLine::RecordLine(void) {
    label = "";
    SafeStrCopy(value, "", 0x14);
    difficulty = 0;
    const char* empty = "";
    name = empty;
    track = empty;
    text[0] = 0;
    widget.visible = 0;
}





// Fills one record line for stat `type`: the best value over every event and difficulty, where it was
// set ("%s - %s": track, friendly name) and the car icon and colour it was set with.
void RecordLine::FindBest(u32 type) {
    int bestEv;
    int bestD;
    int diff;
    int ev;
    bestEv = -1;
    bestD = -1;
    for (diff = 0; diff < 3; diff++) {
        for (ev = 0; ev < GetNumEvents(); ev++) {
            Statistic s(IdentGetCurrentSlot(), type, ev, diff);
            if (s.HasValue()) {
                if (bestEv < 0) {
                    bestEv = ev;
                    bestD = diff;
                } else {
                    Statistic b(IdentGetCurrentSlot(), type, bestEv, bestD);
                    if (s.IsBetterThan(&b)) {
                        bestEv = ev;
                        bestD = diff;
                    }
                }
            }
        }
    }
    label = StatsGetLabel(type);
    if (bestEv < 0) {
        SafeStrCopy(value, "-", 0x14);
        SafeStrCopy(text, "---", 1000);
        name = "-";
        bestD = 0;
        track = "-";
    } else {
        Statistic s(IdentGetCurrentSlot(), type, bestEv, bestD);
        s.Format(value, 0x14);
        EventInfo* event_info = GetEvent(bestEv);
        if (event_info->node->Has("track")) {
            track = GetTrackFriendlyName(event_info->node->GetValue("track"));
        } else {
            track = GetTrackFriendlyName(GetTrack(event_info->track)->name);
        }
        name = event_info->node->GetValue("friendly_name");
        SafeSprintf(text, 1000, "%s - %s", track, name + 1);
        StatChoice choice = s.GetChoice();
        ConfigureRecordChoice(&widget, choice);
        widget.visible = 1;
    }
    difficulty = bestD;
}



// The record's truck icon: caricona.art picture `valid` (the saved _E switch) 3 px left and 3 px down, 6 px wider
// and taller, then the icon, its overlay in the paint saved with the record, dimmed (DrawCarIcon): slot 0's trim
// (stats.cpp Statistic::Commit). Stunt records come only from career races, where trim is the paint raced.
void RecordIcon::Draw(void) {
    if (!visible) {
        return;
    }
    f32 sx;
    f32 sy;
    CalculateScreenPosition(&sx, &sy, this->x, this->y);
    u32 c = valid;
    f32 fw = w;
    f32 fh = h;
    f32 shadowY = 3.0f + sy;
    DrawArtPictureRect(art, sx - 3.0f, shadowY, 0.0f, 6.0f + fw, 6.0f + fh, c, -1);
    CarIcon* e = &icons->icons[icon];
    c = color;
    DrawCarIcon(sx, sy, fw, fh, e, c);
}

// Hides the groups recorded for the other difficulties on each record line.
void GroupHider::Enter(void) {
    for (int i = 0; i < groups.count; i++) {
        UIHideGroup(groups[i]);
    }
}
