// Both players start Versus truck selection together. Each side shows the stats for that player's truck.
// Each player chooses a truck and colour. While choosing a colour, the player sees tinted swatches.
// Otherwise the screen shows the colour name. Once both players are ready, player one confirms to start the race.
// At the truck list, only player one can cancel selection for both players. If either controller disconnects,
// the game also ends selection for both players.
// Talks to: carstats, carclass, driver, caruimod, gart, gtext, pathcareer, rjoy, uiapi, controls.
#include "game/driver.h"
#include "game/keybd.h"
#include "game/carstats.h"

struct gArtSet;
#include "game/uistyle.h"
#include "game/mem.h"
#include "game/mrender.h"
#include "game/common.h"
#include "game/mroll.h"
#include "game/gtext.h"
#include "game/uidraw.h"
#include "game/uiapi.h"
#include "game/carclass.h"
#include "game/rjoy.h"
#include "game/joy.h"
#include "game/gtime.h"
#include "game/window.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/gamedb.h"
#include "game/clamp01.h"
#include "game/controls.h"

#include "game/menuwidget.h"
#include "game/menuwidget_inl.h"
#include "game/menustate.h"
#include "game/mathutil.h"
#include "game/ease.h"
#include <string.h>


#include "game/sessionscreen.h"
// One stat bar (shared with garage.cpp).
#include "game/statbar.h"
#include "game/roll_strings.h"
#include "game/vehcolor.h"
#include "game/carstat.h"
#include "game/strcopy.h"
#include "game/keycode.h"
#include "game/caruimod.h"

// The "UIMulti:PRESS_TO_RACE" lines of "rollcall2.lyt", as it numbers their group.
enum RollCallGroup { kRollGroupPressToRace = 0x1E };

// A stat bar shows one more level at each of these values (statbar.h reads them).
extern const s32 kStatLevelThresholds[3] = {0, 4, 7};


// One player's joined slot ("get_player_info").
struct JoinSlot {
    // The controller channel, -1 when this player has not joined.
    s32 chan;    // offset 0x0
    // The class and car picked in roll call.
    u32 car_class;    // offset 0x4
    u32 car;     // offset 0x8
    u32 rgb;     // offset 0xC
};


JoinSlot gJoinSlots[2];
s32 gColorPickCount;
s32 gJoinLeaveFrames;
u8 gRollCallDone;
u32 gRollCallResult;

// Clears both join slots.
void ClearJoinSlots(void) {
    JoinSlot* j = gJoinSlots;
    for (int i = 0; i < 2; i++) {
        (j++)->chan = -1;
    }
}

// Number of joined players.
int CountActivePlayers(void) {
    int n = 0;
    for (int i = 0; i < 2; i++) {
        if (gJoinSlots[i].chan >= 0) {
            n++;
        }
    }
    return n;
}

// Car, colour and slot of the id-th joined player (slots with chan < 0 are empty).
void GetPlayerInfoByIndex(int id, u32* car, u32* color, s32* slot) {
    JoinSlot* s = gJoinSlots;
    int n = 0;
    int i;
    for (i = 0; i < 2; i++) {
        if (s->chan >= 0) {
            if (n == id) {
                if (car) {
                    *car = gJoinSlots[i].car;
                }
                if (color) {
                    *color = gJoinSlots[i].rgb;
                }
                if (slot) {
                    *slot = gJoinSlots[i].chan;
                }
                return;
            }
            n++;
        }
        s++;
    }
    GamePanic("mroll.cpp: get_player_info got bad index %d (there are only %d players set up)", id, n);
}

// One row of a player's car choice list: a menu value widget (selected flag, value = id).
typedef MenuWidgetBase CarSelItem;

// Returns the smaller signed value. The color picker overwrites this result with the saved trim.
static inline s32 Min(s32 a, s32 b) { return b < a ? b : a; }

// The body colour chooser of the car picker: a menu value widget (MenuWidgetBase at +0) that is also a menu
// state (UICustomControl at +0x10).
class ColorPick : public MenuWidgetBase, public UICustomControl {
public:
    ColorPick(u32* rgb, s32* sel, CarUIScreen* scr);
    // Decrements the roll call color picker count and releases the picker's art.
    virtual ~ColorPick(void) {
        gColorPickCount--;
        gArtForget(art);
    }
    virtual int Key(int key);
    virtual void Draw(void);

    // Car whose colours are offered, 0 until SetVehicle.
    VehicleInfo* vehicle;  // offset 0x28
    // Index into vehicle->colors.
    s32 color;             // offset 0x2C
    s32* colorOut;         // offset 0x30
    u32* rgbOut;           // offset 0x34
    CarUIScreen* screen;   // offset 0x38
    // Which picker this is (0 or 1); each keeps its own saved colour per car.
    s32 slot;              // offset 0x3C
    u8 pad40[0x4];
    // "caricona.art": the swatches and arrows.
    gArtSet* art;            // offset 0x44
    s32 time;              // offset 0x48, ms when the slide started
    // Swatch strip position, in colour indices, easing over 250 ms to target.
    f32 pos;               // offset 0x4C
    f32 target;            // offset 0x50
    // Extra gap of the left arrow after a key press: 5, down 1 a frame.
    f32 leftFlash;         // offset 0x54
    f32 rightFlash;        // offset 0x58
    // The colour's localized name ("UICar:COLOR%d").
    char label[0x40];      // offset 0x5C

    // Remembers the chosen colour for the current car.
    void SaveColor(void) {
        if (vehicle) {
            GetVehicleColor(vehicle, slot)->trim = color;
        }
    }

    // Shows colour `color`: tints the car and names it ("UICar:COLOR%d").
    void ShowColor(void) {
        label[0] = 0;
        if (color >= 0 && color < vehicle->num_colors) {
            u32 rgb = vehicle->colors[color];
            *rgbOut = rgb;
            screen->SetAnim(rgb);
            GetColorName(label, sizeof(label), color);
        }
        *colorOut = color;
    }

    // Starts sliding the swatch strip towards the new colour.
    void Slide(void) {
        s32 now = GetElapsedSeconds() * 1000.0f;
        f32 t = Clamp((now - time) / 250.0f, 0.0f, 1.0f);
        f32 e = Ease(t);
        time = now;
        pos = Lerp(pos, target, e);
        target = color;
    }

    // Saves the colour chosen for the old car, then shows the saved colour of v (the saved trim at once overwrites
    // the clamp to v's colour count).
    void SetVehicle(VehicleInfo* vehicle_info) {
        SaveColor();
        vehicle = vehicle_info;
        color = Min(color, vehicle_info->num_colors - 1);
        color = GetVehicleColor(vehicle, slot)->trim;
        ShowColor();
        time = -250;
        pos = color;
        target = color;
    }
};


namespace {
// A player's car choice list: a menu state over the rows.
class CarSel : public UICustomControl {
public:
    CarSel(s32* slot, u8* car);
    // Leaves the registered picker and color controls to the enclosing roll call panel.
    virtual ~CarSel(void) {}
    virtual void Enter(void);
    virtual int Key(int key);
    void AddSelectionItem(CarSelItem* item);

    CarSelItem* items[4];   // offset 0x18
    // The 3D car preview, told which controller slot is choosing.
    CarUIScreen* car;       // offset 0x28
    s32 count;              // offset 0x2C
    s32 cur;                // offset 0x30
    // This player's JoinSlot::chan (controller channel, -1 none).
    s32* slot;              // offset 0x34
    u8 active;              // offset 0x38
    // Controller name shown in "#controller_1" or "#controller_2".
    char name[0x20];        // offset 0x39

    // Marks the current row (when active) and gives every row the slot.
    void Refresh(void) {
        for (int i = 0; i < count; i++) {
            SetItem(items[i], active && i == cur, *slot);
        }
    }
    void SetSlot(s32 controller_slot);
    // Stores the current selection and refreshes every item using the new index and the active flag.
    void SetCur(s32 selection) {
        cur = selection;
        Refresh();
    }
    // True when the list is active (neither row overrides IsConfirmable, which returns 1, so this is just active).
    u8 Confirmable(void) {
        if (active) {
            for (int i = 0; i < count; i++) {
                if (!items[i]->IsConfirmable()) {
                    return 0;
                }
            }
        }
        return active;
    }
    // Sets whether the current item is highlighted and refreshes the list without changing the selection index.
    void SetActive(u8 enabled) {
        active = enabled;
        Refresh();
    }
};

// Shows controller slot s (no name when negative).
inline void CarSel::SetSlot(s32 controller_slot) {
    *slot = controller_slot;
    car->slot = *slot;
    if (*slot < 0) {
        SafeStrCopy(name, "", 0x20);
    } else {
        SafeStrCopy(name, GetControllerSocketName(*slot), 0x20);
    }
    Refresh();
}
}  // namespace

// The stat panel of the car picker: the car's stats, one bar and caption per stat.
// garage.cpp has its own copy of this panel (same layout, with Clear() in place of this constructor).
struct StatPanel {
    CarStats stats;        // offset 0x0
    // Only bars[3] is put on screen ("#stat_custom_4"); the other rows show numbers.
    StatBar bars[5];       // offset 0x2C
    char text[5][0x64];    // offset 0xF4
    // Set by SetFlag (MenuDoRollCall's argument). StatBar::Draw reads it through the pointer SetPanelCar passes:
    // nonzero draws the smaller captions.
    u8 smallCaptions;      // offset 0x2E8

    StatPanel(void);
    void SetFlag(int v);
};

// The car picker: steps through the car list and updates the colour chooser and stat panel.
class CarPicker : public MenuWidget {
public:
    CarPicker(s32* carClassOut, s32* idOut, ColorPick* colors, StatPanel* stats, CarUIScreen* screen);
    // Deletes the filtered vehicle list owned by this car picker.
    virtual ~CarPicker(void) { delete list; }
    virtual const char* Current(void);
    virtual void Prev(void);
    virtual void Next(void);
    virtual int Unlocked(void);

    // Where the chosen class and car id are written: this player's JoinSlot.
    s32* carClassOut;         // offset 0x10
    s32* idOut;            // offset 0x14
    ColorPick* colors;     // offset 0x18
    StatPanel* stats;      // offset 0x1C
    CarUIScreen* screen;   // offset 0x20
    // The vehicles this player can step through (FilterAvailableCars(6)).
    SessionScreen* list;   // offset 0x24
    s32 index;             // offset 0x28
    // The chosen car's list name, shown by "#carmodel_1" or "#carmodel_2".
    char chassis[0x20];    // offset 0x2C
    // Its display name, returned by Current().
    char name[0x20];       // offset 0x4C
    // 0 shows the lock ("#locker_1"/"_2") and tints the car.
    int unlocked;          // offset 0x6C

    // The car picker calls this at setup and on Next and Prev. A valid index
    // updates the car, tint for locked vehicles, colors and stats together.
    void Select(void) {
        s32 i = index;
        if (i >= 0 && i < list->Count()) {
            const char* c = list->Name(i);
            VehicleInfo* v = FindVehicleNamed(c, 0);
            *idOut = v->id;
            *carClassOut = v->car_class;
            SafeStrCopy(chassis, c, 0x20);
            SafeStrCopy(name, v->display_name, 0x20);
            unlocked = list->Unlocked(index);
            screen->nextTint = unlocked == 0;
            colors->SetVehicle(v);
            SetPanelCar(stats, chassis);
        }
    }
};


// One player's focus group in the join/leave widget. join to continuePrompt are widget groups of "rollcall2.lyt": its
// "UIMulti:PRESS_TO_JOIN" line, the car and colour pickers ("#model_1", "#color_1"), its "UIMulti:READY" label, and
// its "Generic:BACK" and "Generic:CONTINUE" prompts.
struct FocusGroup {
    CarSel* sel;  // offset 0x0
    int join;     // offset 0x4
    int car;      // offset 0x8
    int readyLabel;      // offset 0xC
    int backPrompt;      // offset 0x10
    int continuePrompt;  // offset 0x14
    // State the widgets were last set up for; 0 forces a redraw.
    s32 prev;     // offset 0x18
    // 1 press to join, 2 choosing the car, 3 the colour, 4 ready.
    s32 state;    // offset 0x1C
};

extern s32 gJoinLeaveFrames;


class JoinLeaveWidget : public UICustomControl {
public:
    // Zeroes both focus groups so each starts with an empty selector slot.
    JoinLeaveWidget(void) { memset(groups, 0, sizeof(groups)); }
    // Leaves the two borrowed car selectors to their roll call panels on destruction.
    virtual ~JoinLeaveWidget(void) {}
    virtual void Enter(void);
    virtual void Update(void);
    virtual int Key(int key);

    FocusGroup groups[2];  // offset 0x18
    // AllReady() last frame; a change redraws both groups.
    u8 allReady;           // offset 0x58

    // True when both groups are ready (state 4).
    u32 AllReady(void) {
        int n = 0;
        for (int i = 0; i < 2; i++) {
            s32 st = groups[i].state;
            if (st > 1 && st != 4) {
                return 0;
            }
            if (st == 4) {
                n++;
            }
        }
        return n >= 2;
    }

    // 2 when group k is past the join prompt and not ready, else 0 (each pass of the loop tests group k).
    int Unconfirmed(int k) {
        int n = 0;
        for (int i = 0; i < 2; i++) {
            if (groups[k].state > 1 && groups[k].state != 4) {
                n++;
            }
        }
        return n;
    }

    // Shows the widgets of each focus group whose state changed.
    void UpdateFocus(void) {
        u32 ready = AllReady();
        if (allReady != ready) {
            groups[0].prev = 0;
            groups[1].prev = 0;
        }
        for (u32 i = 0; i < 2; i++) {
            FocusGroup* g = &groups[i];
            if (g->state != g->prev) {
                switch (g->state) {
                case 0:
                    break;
                case 1:
                    UIShowGroup(g->join);
                    UIHideGroup(g->car);
                    UIHideGroup(g->readyLabel);
                    break;
                case 2:
                case 3:
                    UIHideGroup(g->join);
                    UIShowGroup(g->car);
                    UIHideGroup(g->readyLabel);
                    UIShowGroup(g->continuePrompt);
                    if (i != 0 && g->state == 2) {
                        UIHideGroup(g->backPrompt);
                    } else {
                        UIShowGroup(g->backPrompt);
                    }
                    g->sel->SetActive(1);
                    break;
                case 4:
                    UIHideGroup(g->join);
                    UIShowGroup(g->car);
                    UIShowGroup(g->readyLabel);
                    UIHideGroup(g->continuePrompt);
                    UIShowGroup(g->backPrompt);
                    g->sel->SetActive(0);
                    break;
                default:
                    GamePanic("JoinLeaveWidget: invalid state %d found on focus group #%d", g->state, i);
                    break;
                }
                g->prev = g->state;
            }
        }
        (ready ? UIShowGroup : UIHideGroup)(kRollGroupPressToRace);
        if (ready) {
            // both players' Back and Continue prompts
            for (int j = 7; j <= 10; j++) {
                UIHideGroup(j);
            }
        }
        allReady = ready;
    }
};

// Gives the next free focus group choice list s and its widget ids.
static inline void AddFocus(JoinLeaveWidget* w, CarSel* s, int join, int car, int readyLabel, int backPrompt,
                            int continuePrompt) {
    for (int i = 0; i < 2; i++) {
        FocusGroup* g = &w->groups[i];
        if (!g->sel) {
            g->sel = s;
            g->car = car;
            g->join = join;
            g->readyLabel = readyLabel;
            g->backPrompt = backPrompt;
            g->continuePrompt = continuePrompt;
            g->prev = 0;
            if (*s->slot < 0) {
                g->state = 1;
            } else {
                g->state = 2;
            }
            return;
        }
    }
    GamePanic("JoinLeaveWidget: tried to add too many focii! (%d is the max)", 2);
}



int PollRollCallDone(int* out);

// One player's half of the roll-call screen: the car view, colour chooser, stat panel, car picker and the
// choice list over them.
struct RollPanel {
    CarUIScreen screen;  // offset 0x0
    ColorPick color;     // offset 0x124
    StatPanel stats;     // offset 0x1C0
    CarPicker picker;    // offset 0x4AC
    CarSel sel;          // offset 0x51C
    // ColorPick keeps its colour index here; only its constructor reads it, before anything has set it.
    s32 colorIndex;      // offset 0x578

    // Adds the car picker then the color picker to the selector and passes smallCaptions to the stats panel.
    RollPanel(JoinSlot* s, int smallCaptions) : screen(0), color(&s->rgb, &colorIndex, &screen), stats(),
        picker((s32*)&s->car_class, (s32*)&s->car, &color, &stats, &screen), sel(&s->chan, (u8*)&screen) {
        sel.AddSelectionItem(&picker);
        sel.AddSelectionItem(&color);
        stats.SetFlag(smallCaptions);
    }
    // Leaves cleanup of each player's selection controls and car screen to their member destructors.
    ~RollPanel(void) {
    }
};

// Both players' panels.
struct RollPanels {
    RollPanel p1;  // offset 0x0
    RollPanel p2;  // offset 0x57C
    // Builds both join panels with the same caption flag. Head-to-head passes 1 for small captions.
    RollPanels(int smallCaptions) : p1(&gJoinSlots[0], smallCaptions), p2(&gJoinSlots[1], smallCaptions) {}
    // Returns the selected player's writable label buffer for one of the five vehicle stats.
    char* Text(int player, int i) { return (&p1)[player].stats.text[i]; }
    // Returns a player's stat value by address for rows 1, 2, 3 and 5. Row 4 uses a custom bar.
    s32* Value(int player, int i) { return &(&p1)[player].stats.stats.stats[i].value; }
};

// Both players choose a truck and colour. Returns 0 to continue and 1 on exit or disconnect.
// Dialog result 1 opens controls and repeats. Unexpected results trigger GamePanic.
int MenuDoRollCall(int smallCaptions) {
    CarStatsInit();
    LoadCarClassFile();
    RollPanels pp(smallCaptions);
    JoinLeaveWidget w;
    AddFocus(&w, &pp.p1.sel, 3, 1, 5, 7, 9);
    AddFocus(&w, &pp.p2.sel, 4, 2, 6, 8, 10);
    // Build player 1 and player 2 truck-selection menu rows.
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &w, 0, 0),
        MenuItem(0, UIMAP_CONTROL, &pp.p1.sel, 0, 0),
        MenuItem("#carmodel_1", UIMAP_MODEL_VIEW, &pp.p1.screen, 0, 0),
        MenuItem("#carmodel_1", pp.p1.picker.chassis, NoCaption()),
        MenuItem("#model_1", 0x10, NULL, (MenuArg)&pp.p1.picker, 0),
        MenuItem("#color_1", UIMAP_CONTROL, static_cast<UICustomControl*>(&pp.p1.color), 0, 0),
        MenuItem("#locker_1", UIMAP_INT, &pp.p1.picker.unlocked, 0, 0),
        MenuItem("#controller_1", pp.p1.sel.name, NoCaption()),
        MenuItem("#car_position_1", UIMAP_CONTROL, &pp.p1.screen.state, 0, 0),
        MenuItem("#stat_text_1_p1", pp.Text(0, 0), NoCaption()),
        MenuItem("#stat_art_1_p1", UIMAP_INT, pp.Value(0, 0), 0, 0),
        MenuItem("#stat_text_2_p1", pp.Text(0, 1), NoCaption()),
        MenuItem("#stat_art_2_p1", UIMAP_INT, pp.Value(0, 1), 0, 0),
        MenuItem("#stat_text_3_p1", pp.Text(0, 2), NoCaption()),
        MenuItem("#stat_art_3_p1", UIMAP_INT, pp.Value(0, 2), 0, 0),
        MenuItem("#stat_text_4_p1", pp.Text(0, 3), NoCaption()),
        MenuItem("#stat_custom_4_p1", UIMAP_CONTROL, &pp.p1.stats.bars[3], 0, 0),
        MenuItem("#stat_text_5_p1", pp.Text(0, 4), NoCaption()),
        MenuItem("#stat_art_5_p1", UIMAP_INT, pp.Value(0, 4), 0, 0),
        MenuItem(0, UIMAP_CONTROL, &pp.p2.sel, 0, 0),
        MenuItem("#carmodel_2", UIMAP_MODEL_VIEW, &pp.p2.screen, 0, 0),
        MenuItem("#carmodel_2", pp.p2.picker.chassis, NoCaption()),
        MenuItem("#model_2", 0x10, NULL, (MenuArg)&pp.p2.picker, 0),
        MenuItem("#color_2", UIMAP_CONTROL, static_cast<UICustomControl*>(&pp.p2.color), 0, 0),
        MenuItem("#locker_2", UIMAP_INT, &pp.p2.picker.unlocked, 0, 0),
        MenuItem("#controller_2", pp.p2.sel.name, NoCaption()),
        MenuItem("#car_position_2", UIMAP_CONTROL, &pp.p2.screen.state, 0, 0),
        MenuItem("#stat_text_1_p2", pp.Text(1, 0), NoCaption()),
        MenuItem("#stat_art_1_p2", UIMAP_INT, pp.Value(1, 0), 0, 0),
        MenuItem("#stat_text_2_p2", pp.Text(1, 1), NoCaption()),
        MenuItem("#stat_art_2_p2", UIMAP_INT, pp.Value(1, 1), 0, 0),
        MenuItem("#stat_text_3_p2", pp.Text(1, 2), NoCaption()),
        MenuItem("#stat_art_3_p2", UIMAP_INT, pp.Value(1, 2), 0, 0),
        MenuItem("#stat_text_4_p2", pp.Text(1, 3), NoCaption()),
        MenuItem("#stat_custom_4_p2", UIMAP_CONTROL, &pp.p2.stats.bars[3], 0, 0),
        MenuItem("#stat_text_5_p2", pp.Text(1, 4), NoCaption()),
        MenuItem("#stat_art_5_p2", UIMAP_INT, pp.Value(1, 4), 0, 0),
        sMenuEnd,
    };
    const char* layout = gWidescreenDisplay ? "rollcall2_w.lyt" : "rollcall2.lyt";
    MenuDesc desc = {layout, items, PollRollCallDone, 0, 0};
    // Run the truck roll-call menu until players confirm or cancel.
    int result = 1;
    SetInputChannel(-1);
    int run = 1;
    while (run) {
        int r = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
        switch (r) {
        case 0:
            result = 1;
            run = 0;
            break;
        case 1:
            ShowControlsMenu(GetLastKeyChannel());
            break;
        case 2:
            result = 0;
            run = 0;
            break;
        default:
            GamePanic("MenuDoRollCall: received an invalid return value (%d) from the dialog!", r);
            break;
        }
    }
    SetInputChannel(0);
    FreeCarClassFile();
    CarStatsShutdown();
    return result;
}


// Stores the caption flag. Head-to-head sets it to 1 for small captions with alignment 9.
void StatPanel::SetFlag(int v) { smallCaptions = v; }

// Appends the item at the old count, increments count and refreshes the selection state of all items.
void CarSel::AddSelectionItem(CarSelItem* item) {
    int n = count;
    items[n] = item;
    count = n + 1;
    Refresh();
}

// RollPanel's choice list: no rows, active, row 0 current; copies *slot to the car screen's slot and shows the
// controller socket's name (blank when negative). car is RollPanel's CarUIScreen.
CarSel::CarSel(s32* slot, u8* car) {
    this->car = (CarUIScreen*)car;
    this->count = 0;
    this->cur = 0;
    this->slot = slot;
    this->active = 1;
    SafeStrCopy(this->name, "", 0x20);
    this->car->slot = *this->slot;
    if (*this->slot < 0) {
        SafeStrCopy(this->name, "", 0x20);
    } else {
        const char* nm = GetControllerSocketName(*this->slot);
        SafeStrCopy(this->name, nm, 0x20);
    }
    this->Refresh();
}


// Car picker constructor: starts on the car whose id is *idOut (the first car if none matches).
CarPicker::CarPicker(s32* carClassOut, s32* idOut, ColorPick* colors, StatPanel* stats, CarUIScreen* screen) {
    this->carClassOut = carClassOut;
    this->idOut = idOut;
    this->colors = colors;
    this->stats = stats;
    this->screen = screen;
    this->list = FilterAvailableCars(6);
    usesOwnSelection = 1;
    this->index = 0;
    int n = this->list->Count();
    for (int i = 0; i < n; i++) {
        VehicleInfo* v = FindVehicleNamed(this->list->Name(i), 0);
        if (v->id == *idOut) {
            this->index = i;
            break;
        }
    }
    this->Select();
}


// Clears the stats and the five text strings.
StatPanel::StatPanel(void) {
    memset(&stats, 0, sizeof(stats));
    int i;
    for (i = 0; i < 5; i++) {
        text[i][0] = 0;
    }
}

// RollPanel's colour chooser: starts at colour *sel with no car, takes the next gColorPickCount as its GetVehicleColor
// slot (the destructor gives it back) and holds "caricona.art"; ShowColor writes through rgb and sel.
ColorPick::ColorPick(u32* rgb, s32* sel, CarUIScreen* scr) : MenuWidgetBase(1) {
    vehicle = 0;
    color = *sel;
    colorOut = sel;
    rgbOut = rgb;
    screen = scr;
    slot = gColorPickCount++;
    art = gArtGet("caricona.art");
    rightFlash = 0.0f;
    leftFlash = 0.0f;
    label[0] = 0;
}

// Copies the result and returns one when done. Otherwise returns zero without writing it.
int PollRollCallDone(int* out) {
    if (gRollCallDone) {
        *out = gRollCallResult;
        return 1;
    }
    return 0;
}

// Marks both join slots unassigned by setting their controller numbers to -1.
void ResetRollCall(void) { ClearJoinSlots(); }

// Counts join slots with nonnegative controller numbers. Head-to-head needs both players ready to proceed.
int GetRollCallPlayerCount(void) { return CountActivePlayers(); }

// Copies requested car, RGB and controller channel values in active slot order. A missing player index calls GamePanic.
void GetRollCallPlayer(int id, u32* car, u32* color, s32* slot) { GetPlayerInfoByIndex(id, car, color, slot); }

// Returns one only if controllers 0 and 1 are both connected.
int AreFirstTwoControllersConnected(void) {
    int r = 0;
    if (GetControllerConnectionStatus(0) && GetControllerConnectionStatus(1)) {
        r = 1;
    }
    return r;
}

const f32 StatBar::kNormalCaptionSize = 0.43f;
const f32 StatBar::kSmallCaptionSize = 0.37f;

// Not in the game, and never called.
void StatBarRefresh(StatBar* stat_bar) {
    stat_bar->Draw();
    stat_bar->Update();
    stat_bar->Exit();
}




// Colour chooser input: right/left step through the car's colours; bumping an end plays the error sound.
int ColorPick::Key(int key) {
    int handled = 0;
    if (this->IsSelectedForKeyChannel()) {
        handled = 1;
        switch (key) {
        case kKeyRight: {
            bool end = false;
            if (++this->color >= this->vehicle->num_colors) {
                this->color = this->vehicle->num_colors - 1;
                end = true;
            }
            if (end) {
                SuppressKeySound();
                PlayUISound(kUISoundError);
                break;
            }
            this->SaveColor();
            this->ShowColor();
            this->Slide();
            this->rightFlash = 5.0f;
            break;
        }
        case kKeyLeft: {
            bool end = false;
            if (--this->color < 0) {
                this->color = 0;
                end = true;
            }
            if (end) {
                SuppressKeySound();
                PlayUISound(kUISoundError);
                break;
            }
            this->SaveColor();
            this->ShowColor();
            this->Slide();
            this->leftFlash = 5.0f;
            break;
        }
        default:
            handled = 0;
            break;
        }
    }
    return handled;
}

// In Versus, show the color strip while the truck's color picker has focus. Fade and clip swatches at the edges.
// Center the saved color immediately when the truck changes. Slide to a new color over a quarter second.
// Each arrow appears only if another color lies that way. A step nudges that arrow outward if still visible.
// Out of focus, show the color name instead. The label is blank until a truck is assigned.
void ColorPick::Draw(void) {
    if (this->vehicle && this->IsSelected()) {
        f32 x;
        f32 y;
        CalculateScreenPosition(&x, &y, this->x, this->y);
        f32 w = this->w;
        f32 h = this->h;
        // Slide the target color to the center over a quarter second
        f32 cell = w / 3.5f;
        s32 now = GetElapsedSeconds() * 1000.0f;
        f32 t = Clamp((now - this->time) / 250.0f, 0.0f, 1.0f);
        f32 e = Ease(t);
        f32 cur = this->pos + e * (this->target - this->pos);
        f32 start = x + w / 2.0f - cell / 2.0f - cell * cur;
        int i;
        for (i = 0; i < this->vehicle->num_colors; i++) {
            f32 sx = start + i * cell;
            if (sx + cell > x && sx < x + w) {
                f32 d = sx + cell / 2.0f - x;
                if (d > w / 2.0f) {
                    d = w - d;
                }
                u8 alpha = (s32)(255.0f * LerpRange(0.0f, w / 2.0f, 0.3f, 1.0f, d));
                u32 tints[2];  // the swatch colour and its frame
                tints[0] = (this->vehicle->colors[i] & 0xFFFFFF) | (alpha << 24);
                tints[1] = (alpha << 24) | 0xFFFFFF;
                if (sx > x && sx + cell < x + w) {
                    DrawArtPictureRect(this->art, sx, y, 0.0f, cell, h, 3, tints[0]);
                    DrawArtPictureRect(this->art, sx, y, 0.0f, cell, h, 6, tints[1]);
                } else if (sx > x) {
                    f32 vis = cell - (sx + cell - (x + w));
                    f32 u = vis / cell;
                    DrawCroppedPicture(this->art, 3, sx, y, vis, h, 0.0f, 0.0f, u, 1.0f, tints[0]);
                    DrawCroppedPicture(this->art, 6, sx, y, vis, h, 0.0f, 0.0f, u, 1.0f, tints[1]);
                } else {
                    f32 vis = cell - (x - sx);
                    f32 u = (cell - vis) / cell;
                    DrawCroppedPicture(this->art, 3, x, y, vis, h, u, 0.0f, 1.0f, 1.0f, tints[0]);
                    DrawCroppedPicture(this->art, 6, x, y, vis, h, u, 0.0f, 1.0f, 1.0f, tints[1]);
                }
            }
        }
        // Hide arrows at the limits but keep reducing both flash offsets
        if (this->IsSelected()) {
            if (this->color > 0) {
                gArtSet* art = GetBlinkerArt(0);
                f32 ah = GetArtHeight(art, 1);
                f32 over = h - ah;
                f32 ay = y - over / 2.0f;
                f32 gap = 4.0f + this->leftFlash;
                DrawArtPictureAtPosition(art, 1, x - GetPictureWidth(art, 1) - gap, ay, 0.0f);
            }
            if (this->color < this->vehicle->num_colors - 1) {
                gArtSet* art = GetBlinkerArt(1);
                f32 over = h - GetArtHeight(art, 1);
                f32 ay = y - over / 2.0f;
                DrawArtPictureAtPosition(art, 1, 4.0f + this->rightFlash + (x + w), ay,
                            0.0f);
            }
            f32 l = this->leftFlash - 1.0f;
            this->leftFlash = MaxF(0.0f, l);
            f32 r = this->rightFlash - 1.0f;
            this->rightFlash = MaxF(0.0f, r);
        }
    } else {
        f32 x = this->x;
        f32 y = this->y;
        f32 w = this->w;
        f32 h = this->h;
        DrawStyledLabel(0xCC, x + 0.5f * w, y + 0.5f * h, 0.0f, w, h, 1.0f, this->label, 0, 0);
    }
}

// Refreshes selection and controller IDs for the car and color controls when the selector opens.
void CarSel::Enter(void) { Refresh(); }


// Refreshes and returns one only when active on the last key channel. Otherwise returns zero.
int CarSel::Key(int key) {
    if (*this->slot != GetLastKeyChannel() || !this->active) {
        return 0;
    }
    this->Refresh();
    return 1;
}


// Returns the display name cached when the car picker selected a vehicle.
const char* CarPicker::Current(void) { return name; }


// Advances the index, wraps to zero at the list count and calls Select.
void CarPicker::Next(void) {
    this->index++;
    if (this->index >= this->list->Count()) {
        this->index = 0;
    }
    this->Select();
}


// Moves back one index, wraps a negative result to Count() - 1 and calls Select.
void CarPicker::Prev(void) {
    if (--this->index < 0) {
        this->index = this->list->Count() - 1;
    }
    this->Select();
}

// Returns the current car's unlocked value from the list or zero if the index is out of range.
int CarPicker::Unlocked(void) {
    s32 i = index;
    if (i >= 0 && i < list->Count()) {
        return list->Unlocked(i);
    }
    return 0;
}



// Opens the roll call with both players in: clears gRollCallDone, gives group i controller i at state 2, and zeroes
// prev so UpdateFocus sets every group's widgets again.
void JoinLeaveWidget::Enter(void) {
    gRollCallDone = 0;
    for (int i = 0; i < 2; i++) {
        this->groups[i].sel->SetSlot(i);
        this->groups[i].state = 2;
    }
    this->allReady = 0;
    this->groups[0].prev = 0;
    this->groups[1].prev = 0;
    this->UpdateFocus();
}


// Every update ends Versus truck selection with a cancel result if either Wii Remote is disconnected.
// Every tenth update also clears a missing player's assignment and selects the join prompt before closing.
void JoinLeaveWidget::Update(void) {
    if (++gJoinLeaveFrames % 10 == 0) {
        for (u32 i = 0; i < 2; i++) {
            if (this->groups[i].state > 1 && !GetControllerConnectionStatus(*this->groups[i].sel->slot)) {
                FocusGroup* g = &this->groups[i];
                g->sel->SetSlot(-1);
                g->state = 1;
            }
        }
    }
    this->UpdateFocus();
    if (!AreFirstTwoControllersConnected()) {
        gRollCallDone = 1;
        gRollCallResult = 0;
    }
}


// Join/leave input for the first two key channels. Escape: a player who owns a group steps it back one state (when
// that returns it to the first step, the group's state becomes 2 and player 0's ends the roll call with result 0,
// another player only gets the UI sound); with no group it ends the roll call with result 0. Enter: when all are
// ready, player 0 ends the roll call with result 2 (the others only get the UI sound); else confirms the player's
// group, or joins its own controller's group when that is free (state 1).
int JoinLeaveWidget::Key(int key) {
    int ctrl = GetLastKeyChannel();
    if (ctrl >= 2) {
        return 0;
    }
    FocusGroup* c = &this->groups[ctrl];
    int same = ctrl == *c->sel->slot;
    u8 owns = 0;
    if (c->state > 1 && same) {
        owns = 1;
    }
    int mine = owns ? ctrl : -1;
    int free = c->state == 1 ? ctrl : -1;
    switch (key) {
    // If Escape reaches state 1, restore state 2 even when player 0 ends the roll call.
    case kKeyEscape:
        if (mine >= 0) {
            FocusGroup* g = &this->groups[mine];
            if (--g->state == 1) {
                if (mine == 0) {
                    gRollCallDone = 1;
                    gRollCallResult = 0;
                } else {
                    SuppressKeySound();
                    PlayUISound(kUISoundError);
                }
                g->state = 2;
            }
            g->sel->SetCur(g->state != 2);
        } else {
            gRollCallDone = 1;
            gRollCallResult = 0;
        }
        break;
    // Once everyone is ready, only controller 0 can finish. Otherwise confirm a selection or join a free slot.
    case kKeyEnter:
        if (this->AllReady()) {
            if (ctrl == 0) {
                gRollCallDone = 1;
                gRollCallResult = 2;
            } else {
                SuppressKeySound();
                PlayUISound(kUISoundError);
            }
        } else if (mine >= 0) {
            FocusGroup* g = &this->groups[mine];
            if (this->Unconfirmed(mine) > 0) {
                if (g->state > 1 && g->sel->Confirmable()) {
                    g->state++;
                    g->sel->SetCur(g->state != 2);
                }
            }
        } else if (free >= 0) {
            this->groups[free].sel->SetSlot(ctrl);
            this->groups[free].state = 2;
        }
        break;
    case 'o':
        break;
    default:
        return 0;
    }
    return 1;
}
