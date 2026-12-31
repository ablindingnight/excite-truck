// Garage: the truck and paint pick (Excite Race, Challenge) and the career's truck unlock screen. Versus picks in
// mroll.cpp; tutorials set the truck. Truck lists: SessionScreen. Talks to: caruimod, driver, unlocks, achieve.
// 1. Truck dialog (carchoose2a.lyt; skipped for a one-truck list, as in Challenge): Left/Right step through the career
//    list (pathcareer.cpp), locked trucks too: those show black with locked.img's lock and no Continue, and Enter plays
//    the error sound; Back cancels. An _E is a truck's star version, a truck of its own ("a new paint job" on screen):
//    once open, the name has a star and Up/Down switch to it and back. Also shown: the stats, a bar picture by tier,
//    and Races Run and S Grades: "n/10", "n/3" while the _E is shut (10 races or 3 S grades open it), then counts.
// 2. Paint dialog (carchoose2b.lyt): Left/Right pick one of 12 colours (dirt.val shared_body_colors, the same for
//    every truck). Enter: done. Back: to the truck dialog, or with one truck, cancel. A cancel gives 0.
// 3. Each step is stored at once, and kept on Back: the truck (the garage reopens on it until the profile changes),
//    and in the profile ('Drvr', driver.cpp) each truck's _E switch and paint index, in VehicleColor trim for the
//    career list, body for Challenge's one truck (two saved fields; that truck: the course's vehicle_map, no _E).
// 4. Unlock screen (carunlock.lyt), only via evpath.cpp ShowUnlockedCarsBetweenPoints: after a career race and for
//    Mammoth_E (not an _E; an S on every Mirror event). Each truck in turn: trophy sound, "You have unlocked a new
//    truck!" (an _E: "... a new paint job!", in the paint just raced); Continue 2 s after its model loads, or after
//    20 s. Unused (proof at each): the locked-truck override, the random pick, the tune menu, #unlock_pts, its stats.
#include "game/achieve.h"
#include "game/driver.h"
#include "game/vidsetup.h"
#include "game/uiobjs.h"
#include "game/mrender.h"
#include "game/simplearray.h"
#include "game/common.h"
#include "game/texture.h"
#include "game/uidraw.h"
#include "game/uiapi.h"
#include "game/carclass.h"
#include "game/ident.h"
#include "game/keybd.h"
#include "game/random.h"
#include "game/mem.h"
#include "game/window.h"
#include "game/uianime.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/gart.h"
#include "game/locstring.h"
#include "game/gamedb.h"
#include "game/menustate.h"
#include <math.h>
#include "game/nearzero.h"
#include "game/round.h"
#include "game/sessionscreen.h"
#include "game/statbar.h"
#include "game/roll_strings.h"
#include "game/caricontable.h"
#include "game/vehcolor.h"
#include "game/carstats.h"

#include <string.h>
#include "game/widgetwin.h"
#include "game/joy.h"

// The 3D car view (caruimod.cpp).
#include "game/caruimod.h"
#include "game/pathcareer.h"
#include "game/strcopy.h"
#include "game/carstat.h"
#include "game/keycode.h"
#include "game/heapmark.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
#include "game/tunemenu.h"
#include "game/unlocks.h"

// The "Generic:CONTINUE" prompt of "carchoose2a.lyt", as it numbers it.
enum GarageGroup { kGarageGroupContinue = 2 };


// The car last picked (its id) and its car class, for a list of several cars and for a one-car list. The id starts at
// 0, which is no car's, so the list opens on its first car; the class starts at 2 (Featherweight) and nothing reads it.
struct GaragePair {
    // Starts the pair cleared (see Clear). Each of gGarageSelections' four pairs runs it once.
    GaragePair(void) { Clear(); }
    // Sets single_car and car to 0 and both class fields to 2.
    void Clear(void) {
        single_car = 0;
        car = 0;
        single_car_class = 2;
        car_class = 2;
    }
    s32 car;               // offset 0x0
    s32 car_class;         // offset 0x4
    s32 single_car;        // offset 0x8
    s32 single_car_class;  // offset 0xC
};

// The garage's picks for the current profile (cleared when the profile changes), and whether the list being shown has
// one car.
struct GarageFlags {
    // Starts with profile slot -1 and the one-car list flag clear.
    GarageFlags(void) {
        profile_slot = -1;
        one_car_list = 0;
    }
    s32 profile_slot;              // offset 0x0, profile slot
    bool one_car_list;     // offset 0x4
    u8 pad5[0x3];
    // Indexed by SelectVehicleAndColor's slot, which every caller passes as 0.
    GaragePair pairs[4];   // offset 0x8
};


static GarageFlags gGarageSelections;
static char
    gGarageUnlockPointsText[0x70];  // The "#unlock_pts" caption; nothing writes it, so it is always empty.
namespace {
class CarPick;
}

// The car icon table (caricons.val): two icons per Car entry, plain and "_e"; shared by the car lists and
// released with the last one.
struct CarIconTable;
CarIconTable* gCarIcons;
s32 gCarIconsRefCount;
CarPick* gGarageCarPick;

// Animated slot: shown value chases the selected one.
struct SlotAnim {
    // Icon drawn: 0 plain, 1 extreme (car list).
    s32 shown;  // offset 0x0
    s32 sel;    // offset 0x4
    // Flip progress: up to 1, jumps to -1 and climbs back to 0; the height drawn follows 1 - |t|.
    f32 t;      // offset 0x8

    // One frame of the flip: t climbs to 1 while the slot squashes flat, then shown takes sel and t climbs from -1 back
    // to 0 while it grows back.
    void Step(f32 dt) {
        if (sel != shown) {
            t = t + 6.0f * dt;
            if (t >= 1.0f) {
                shown = sel;
                t = t - 2.0f;
            }
        } else {
            f32 next = t + 6.0f * dt;
            if (0.0f < next) {
                next = 0.0f;
            }
            t = next;
        }
    }
};


// One list entry: its two icons (plain, extreme), the car, and the colour value shown for it.
struct CarEntry {
    s32 icon[2];           // offset 0x0
    VehicleInfo* vehicle;  // offset 0x8
    // Whether the list offers its extreme version.
    u8 extreme;            // offset 0xC
    // Paint colour drawn instead of the saved paint; 0 (car list) for the saved one.
    u32 value;             // offset 0x10
};


// The stat panel: the car's stats, one bar and caption per stat. mroll.cpp has its own copy of this panel.
struct StatPanel {
    CarStats stats;        // offset 0x0
    // SetPanelCar binds all five; only the truck dialog shows one, bars[3], as #stat_custom_4.
    StatBar bars[5];       // offset 0x2C
    // The stat names, for #stat_text_1 to 5.
    char text[5][0x64];    // offset 0xF4
    // Never set in garage.cpp (Clear skips it), yet the stat bar reads it to pick its caption size.
    u8 smallCaptions;      // offset 0x2E8

    // Zeros the CarStats record and empties each of the five text strings.
    void Clear(void) {
        memset(&stats, 0, sizeof(CarStats));
        for (int i = 0; i < sizeof(text) / sizeof(text[0]); i++) {
            text[i][0] = 0;
        }
    }

};

// Returns 0, as PollFrontEndSelectionMenu always does (popwarn.cpp), so the poll never ends the truck dialog.
int CarChooseMenuCallback(int* item) { return PollFrontEndSelectionMenu(item); }

// Returns 0 the same way: the paint dialog ends only by its Enter and Escape items.
int CarChoose2bMenuCallback(int* item) { return PollFrontEndSelectionMenu(item); }


int ConfirmGarageCar(int);
int PickRandomGarageCar(int);

namespace {

// The slot strip: one animated slot per entry of a garage list, plus the icon frame art.
class SlotStrip : public UICustomControl {
public:
    // CarSlotList's base constructor allocates n zeroed SlotAnim entries,
    // loads caricona.art and cariconb.tex and resets the selection to 0.
    SlotStrip(int n) {
        count = n;
        slots = new ("icon") SlotAnim[count];
        for (int i = 0; i < count; i++) {
            SlotAnim* slot_anim = &slots[i];
            slot_anim->sel = 0;
            slot_anim->shown = 0;
            slot_anim->t = 0.0f;
        }
        art = gArtGet("caricona.art");
        tex = LoadTextureByName("cariconb.tex", 0);
        sel = 0;
    }
    // Deletes the slot animation array, then releases the strip's art and texture.
    virtual ~SlotStrip(void) {
        delete[] slots;
        gArtForget(art);
        gxForgetTexture(tex);
    }
    virtual void Update(void);
    virtual void Draw(void);
    virtual void DrawSlot(int i, s32 shown, f32 x, f32 y, f32 w, f32 h, f32 alpha) = 0;  // 0x60
    // The body of SlotStrip::Update once more, as an inline for CarSlotList::Update.
    void UpdateAnims(void) {
        int i;
        SlotAnim* slot_anim;
        f32 dt;
        dt = GetUIFrameTime();
        pos = pos + 0.2f * ((f32)sel - pos);
        for (i = 0; i < count; i++) {
            slot_anim = &slots[i];
            slot_anim->Step(dt);
        }
    }

    SlotAnim* slots;  // offset 0x18
    s32 count;        // offset 0x1C
    // cariconb.tex, drawn behind the slots.
    s32 tex;          // offset 0x20
    // caricona.art: the slot pictures and the selection frame.
    gArtSet* art;          // offset 0x24
    f32 pos;          // offset 0x28: eased toward sel
    s32 sel;          // offset 0x2C
};

// The car slot list: one animated slot and one entry per car of `list`, starting on the car `car` points at.
class CarSlotList : public SlotStrip {
public:
    CarSlotList(SessionScreen* list, s32* carClassOut, s32* car, StatPanel* panel, CarUIScreen* ui);
    // The CarPick and ColorPick destructors free their entries here. They free the
    // shared icons when the reference count drops to zero.
    virtual ~CarSlotList(void) {
        delete[] entries;
        if (--gCarIconsRefCount == 0) {
            delete gCarIcons;
            gCarIcons = 0;
        }
    }
    virtual void Update(void);
    virtual void DrawSlot(int i, s32 shown, f32 x, f32 y, f32 w, f32 h, f32 alpha);
    s32 GetCount(void);
    CarEntry* GetEntry(int entry_index);
    void SetSelection(s32 selection, int set);
    // Provides the selected chassis for the garage model and color list. The tuning shortcut is inactive.
    char* Chassis(void) { return chassis; }
    // Returns the garage caption buffer, including the star marker when the list has an extreme version.
    char* Name(void) { return name; }
    // The saved paint index: body for a one-truck list, else trim. High-score rows save slot 0's trim (stats.cpp),
    // so a Challenge record's icon (recordicon.h ConfigureRecordChoice) shows the truck in its trim paint, last set
    // by the career garage or Versus player 1 (mroll.cpp), not in the paint raced.
    u32 GetSelColor(void) const {
        VehicleInfo* vehicle = FindVehicleNamed(chassis, 0);
        if (gGarageSelections.one_car_list) {
            return GetVehicleColor(vehicle, 0)->body;
        }
        return GetVehicleColor(vehicle, 0)->trim;
    }
    // The index of the car shown, for CarPick::Key's _E switch and the random pick.
    s32 SelectedCar(void) const { return sel; }  // index of the car shown
    // Shows car `sel` of the list and makes it the pick: its name (the _E's when open and switched on; a star once
    // open), stats, lock tint, Races Run and S Grades ("n/needed" until the _E opens), and paint.
    void ShowCar(s32 sel) {
        const char* name = list->Name(sel);
        VehicleInfo* info = FindVehicleNamed(name, 0);
        const char* base = name;
        if (GetVehicleColor(info, 0)->extreme && list->HasExtreme(sel)) {
            name = list->ExtremeName(sel);
        }
        VehicleInfo* vehicle = FindVehicleNamed(name, 0);
        SafeStrCopy(chassis, vehicle->chassis, 0x20);
        if (list->HasExtreme(sel)) {
            SafeSprintf(this->name, 0x40, "\\extreme_star %s", vehicle->display_name + 1);
        } else {
            SafeStrCopy(this->name, vehicle->display_name, 0x40);
        }
        icon = list->HasExtreme(sel) ? 5 : -1;
        *car = vehicle->id;
        *carClassOut = vehicle->car_class;
        SetPanelCar(panel, vehicle->chassis);
        ui->nextTint = list->Unlocked(sel) == 0;
        s32 races = -1;
        s32 aaas = -1;
        if (!GetUnlockReq(base, &races, &aaas)) {
            aaas = -1;
            races = -1;
        }
        if (!list->HasExtreme(sel) && races >= 0 && aaas >= 0) {
            SafeSprintf(racesText, 0x10, "%d/%d", AchievementsGetModelStat(0, chassis), races);
            SafeSprintf(aaaText, 0x10, "%d/%d", AchievementsGetModelStat(1, chassis), aaas);
        } else {
            FormatIntWithPrefix(racesText, 0x10, AchievementsGetModelStat(0, chassis));
            FormatIntWithPrefix(aaaText, 0x10, AchievementsGetModelStat(1, chassis));
        }
        ShowCarColor();
    }
    // Paints the 3D truck: in the paint list the selected slot's colour, in the truck list the saved paint.
    void ShowCarColor(void) {
        VehicleInfo* vehicle = FindVehicleNamed(chassis, 0);
        u32 col = GetSelColor();
        u32 anim = entries[sel].value;
        ui->SetAnim(anim ? anim : vehicle->colors[col]);
    }

    // Where ShowCar writes the shown car's class, a GaragePair field that nothing reads.
    s32* carClassOut;   // offset 0x30
    // Gets the shown car's id (a GaragePair pick); the list opens on it.
    s32* car;           // offset 0x34
    StatPanel* panel;   // offset 0x38
    // #races_run text: model stat 0 (races), as "n/needed" for a car whose extreme version is still locked.
    char racesText[0x10];  // offset 0x3C
    CarUIScreen* ui;    // offset 0x4C
    // #aaa text: model stat 1 (AAA grades = S grades, "S Grades" on screen), shown the same way.
    char aaaText[0x10]; // offset 0x50
    // Chassis of the car on screen (the extreme one's when that is shown).
    char chassis[0x20]; // offset 0x60
    // Caption: display name, with a star when the list has the extreme version.
    char name[0x40];    // offset 0x80
    // #locker's picture of locked.img: 1 at setup, then 0 (the lock) while the loaded model is tinted as locked.
    s32 locker;            // offset 0xC0
    s32 icon;           // offset 0xC4, set (5 when the list offers the _E, else -1), never read
    CarIconTable* icons;    // offset 0xC8
    CarEntry* entries;  // offset 0xCC
    SessionScreen* list;   // offset 0xD0
};

// The car list, the garage's current list while it runs.
class CarPick : public CarSlotList {
public:
    // Initializes the base car slot list and registers this picker as gGarageCarPick.
    CarPick(SessionScreen* list, s32* carClassOut, s32* car, StatPanel* panel, CarUIScreen* ui)
        : CarSlotList(list, carClassOut, car, panel, ui) {
        gGarageCarPick = this;
    }
    // Clears the shared car picker pointer when vehicle and color selection ends.
    virtual ~CarPick(void) { gGarageCarPick = 0; }
    virtual int Key(int key);
};

// The paint list: one entry per colour of the chosen car.
class ColorPick : public CarSlotList {
public:
    ColorPick(SessionScreen* list, s32* carClassOut, s32* car, StatPanel* panel, CarUIScreen* ui, u32* out);
    // Deletes the list of paint choices when the garage color dialog closes, including on Back.
    virtual ~ColorPick(void) { delete colors; }
    virtual int Key(int key);
    virtual void DrawSlot(int i, s32 shown, f32 x, f32 y, f32 w, f32 h, f32 alpha);
    void ShowSelectionColor(void);
    void ApplyColor(s32 color_index);

    SessionScreen* colors;  // offset 0xD4
    // Set, never read.
    CarUIScreen* ui2;   // offset 0xD8
    // Where DisplaySelectedColor writes the chosen paint.
    u32* out;           // offset 0xDC
    char colorText[0x100];  // offset 0xE0: the "UICar:COLOR%d" label
};

}  // namespace

u32 GetGarageSelectedColor(CarSlotList* slots);


// Caption art by difficulty: car_bar1_e, _s and _m.art.
struct BarArts { const char* art[3]; };
// #car_bar_color's art by career tier (Excite, Super Excite, Mirror); only the truck dialog has that widget.
inline const char* BarArt(int bar) {
    static const BarArts arts = {{"car_bar1_e.art", "car_bar1_s.art", "car_bar1_m.art"}};
    BarArts a = *(BarArts*)&arts;
    // The index is read through a reference, so it is read again for each menu.
    const int& b = bar;
    return a.art[b];
}

// Builds the paint list for SelectVehicleAndColor with one entry per colour of the chosen chassis.
static inline SessionScreen* MakeColorList(CarPick& cars) {
    VehicleInfo* vehicle = FindVehicleNamed(cars.Chassis(), 0);
    SessionScreen* colors = CreateChassisList(vehicle->num_colors);
    for (int i = 0; i < vehicle->num_colors; i++) {
        colors->Add(cars.Chassis(), 1, 0);
    }
    return colors;
}

// Walks the entries of a car slot list; it starts on the first one.
struct SlotIter {
    // Keeps the supplied car slot list and points the iterator at entry zero.
    SlotIter(CarSlotList* slots) {
        list = slots;
        Set(0);
    }
    // Points the paint iterator at the requested garage entry without checking its index.
    void Set(int i) { cur = list->GetEntry(i); }
    // Returns the number of slots to fill from the vehicle's color table.
    int Count(void) { return list->GetCount(); }
    // Gives the paint loop access to the current slot's vehicle and color value.
    CarEntry* operator->(void) { return cur; }
    CarSlotList* list;
    CarEntry* cur;
};

// SelectVehicleAndColor uses this to set the starting color selection,
// fill the slots from the vehicle colors and show the selection.
inline ColorPick::ColorPick(SessionScreen* list, s32* carClassOut, s32* car, StatPanel* panel, CarUIScreen* ui,
                            u32* out)
    : CarSlotList(list, carClassOut, car, panel, ui) {
    ui2 = ui;
    colors = list;
    this->out = out;
    SetSelection(GetGarageSelectedColor(this), 1);
    SlotIter it(this);
    for (int i = 0; i < it.Count(); i++) {
        it.Set(i);
        it->value = it->vehicle->colors[i];
    }
    ShowSelectionColor();
}

// Runs the garage (see top): the truck dialog (carchoose2a.lyt; Back cancels) unless the list has one truck, then the
// paint dialog (carchoose2b.lyt; Back goes to the trucks, or with one truck cancels). Writes the last truck shown (its
// _E when switched on) to *vehicle even when cancelled, and each paint shown to *color; returns 0 when cancelled.
int SelectVehicleAndColor(s32* vehicle, u32* color, int slot, SessionScreen* screen, int difficulty) {
    int cur = IdentGetCurrentSlot();
    if (gGarageSelections.profile_slot != cur) {
        gGarageSelections.profile_slot = cur;
        for (int i = 0; i < ARRAY_SIZE(gGarageSelections.pairs);) {
            gGarageSelections.pairs[i++].Clear();
        }
    }
    gGarageSelections.one_car_list = screen->Count() == 1;
    LoadCarClassFile();
    CarStatsInit();
    int dialog_result = -1;
    {
        CarUIScreen ui(0);
        ui.slot = GetLastKeyChannel();
        StatPanel panel;
        panel.Clear();
        s32* carClassOut = gGarageSelections.one_car_list ? &gGarageSelections.pairs[slot].single_car_class
                                                          : &gGarageSelections.pairs[slot].car_class;
        CarPick cars(screen, carClassOut,
                     gGarageSelections.one_car_list ? &gGarageSelections.pairs[slot].single_car
                                                    : &gGarageSelections.pairs[slot].car,
                     &panel, &ui);
        for (;;) {
            // Show the vehicle picker when more than one chassis is available.
            if (!gGarageSelections.one_car_list) {
                MenuItem items[] = {
                    MenuItem("#car_model", UIMAP_MODEL_VIEW, &ui, 0, 0),
                    MenuItem("#car_model", UIMAP_TEXT, cars.Chassis(), 0, 0),
                    MenuItem("#car_name", UIMAP_TEXT, cars.Name(), 0, 0),
                    MenuItem("#car_position", UIMAP_CONTROL, &ui.state, 0, 0),
                    CaptionItem("#stat_text_1", panel.text[0], 0),
                    MenuItem("#stat_art_1", UIMAP_INT, &panel.stats.stats[0].value, 0, 0),
                    CaptionItem("#stat_text_2", panel.text[1], 0),
                    MenuItem("#stat_art_2", UIMAP_INT, &panel.stats.stats[1].value, 0, 0),
                    CaptionItem("#stat_text_3", panel.text[2], 0),
                    MenuItem("#stat_art_3", UIMAP_INT, &panel.stats.stats[2].value, 0, 0),
                    CaptionItem("#stat_text_4", panel.text[3], 0),
                    MenuItem("#stat_custom_4", UIMAP_CONTROL, &panel.bars[3], 0, 0),
                    CaptionItem("#stat_text_5", panel.text[4], 0),
                    MenuItem("#stat_art_5", UIMAP_INT, &panel.stats.stats[4].value, 0, 0),
                    CaptionItem("#unlock_pts", gGarageUnlockPointsText, 0),
                    MenuItem("#locker", UIMAP_INT, &cars.locker, 0, 0),
                    CaptionItem("#car_bar_color", BarArt(difficulty), 0),
                    MenuItem("#races_run", UIMAP_TEXT, cars.racesText, 0, 0),
                    CaptionItem("#aaa", cars.aaaText, 0),
                    MenuItem(0, UIMAP_CONTROL, &cars, 0, 0),
                    MenuItem(0x72, 0, PickRandomGarageCar),
                    MenuItem(kKeyEscape, kUIDialogBack),
                    MenuItem(kKeyEnter, -2, ConfirmGarageCar),
                    sMenuEnd,
                };
                const char* lyt = gWidescreenDisplay ? "carchoose2a_w.lyt" : "carchoose2a.lyt";
                MenuDesc desc = {lyt, items, CarChooseMenuCallback, 0, 0};
                HeapMark mark("choosevehicle1");
                dialog_result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
            }
            // Open the paint picker directly for a single chassis, or after confirming a car.
            if (gGarageSelections.one_car_list || dialog_result == -2) {
                HeapMark mark("choosevehicle2");
                SessionScreen* colors = MakeColorList(cars);
                s32* paintListClassOut = gGarageSelections.one_car_list
                                             ? &gGarageSelections.pairs[slot].single_car_class
                                             : &gGarageSelections.pairs[slot].car_class;
                ColorPick paint(colors, paintListClassOut,
                                gGarageSelections.one_car_list ? &gGarageSelections.pairs[slot].single_car
                                                               : &gGarageSelections.pairs[slot].car,
                                &panel, &ui, color);
                // carchoose2b.lyt has no #locker, #car_bar_color, #races_run or #aaa widget: those four show nothing.
                MenuItem items[] = {
                    MenuItem(0, UIMAP_CONTROL, &paint, 0, 0),
                    MenuItem("#car_model", UIMAP_MODEL_VIEW, &ui, 0, 0),
                    CaptionItem("#car_model", cars.Chassis(), 0),
                    CaptionItem("#car_name", cars.Name(), 0),
                    CaptionItem("#color_name", paint.colorText, 0),
                    MenuItem("#car_position", UIMAP_CONTROL, &ui.state, 0, 0),
                    MenuItem("#locker", UIMAP_INT, &cars.locker, 0, 0),
                    CaptionItem("#car_bar_color", BarArt(difficulty), 0),
                    CaptionItem("#races_run", cars.racesText, 0),
                    CaptionItem("#aaa", cars.aaaText, 0),
                    MenuItem(kKeyEscape, kUIDialogBack),
                    MenuItem(kKeyEnter, kUIDialogOk),
                    sMenuEnd,
                };
                MenuDesc desc = {"carchoose2b.lyt", items, CarChoose2bMenuCallback, 0, 0};
                int color_result = UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
                if (color_result == -2 && gGarageSelections.one_car_list) {
                    dialog_result = color_result;
                } else if (color_result == -1 && !gGarageSelections.one_car_list) {
                    continue;
                }
            }
            // Unused: (see top) the tune menu. dialog_result is only -1 (Back) or -2 (OK): no item, poll or widget of
            // either dialog gives 3.
            if (dialog_result != 3) {
                break;
            }
            ShowCarTuneMenu(cars.Chassis());
        }
    }
    CarStatsShutdown();
    FreeCarClassFile();
    s32* selected_vehicle = gGarageSelections.one_car_list ? &gGarageSelections.pairs[slot].single_car
                                                           : &gGarageSelections.pairs[slot].car;
    *vehicle = *selected_vehicle;
    return dialog_result != -1;
}


// Writes the selected paint's colour to *out (the caller's colour) and shows it (tint and "UICar:COLOR%d" label).
static inline void DisplaySelectedColor(ColorPick* cp, VehicleInfo* vehicle) {
    *cp->out = vehicle->colors[cp->sel];
    cp->ShowCarColor();
    GetColorName(cp->colorText, sizeof(cp->colorText), cp->sel);
}

// ColorPick starts the preview with the selected body color for a
// one-car list or the trim color otherwise.
void ColorPick::ShowSelectionColor(void) {
    VehicleInfo* vehicle = FindVehicleNamed(chassis, 0);
    if (gGarageSelections.one_car_list) {
        GetVehicleColor(vehicle, 0)->body = sel;
    } else {
        GetVehicleColor(vehicle, 0)->trim = sel;
    }
    DisplaySelectedColor(this, vehicle);
}

// Returns the strip count used to allocate the garage entries and bound the paint loop.
s32 CarSlotList::GetCount(void) { return count; }

// Returns a pointer into the garage entry array at the iterator's index, with no bounds check.
CarEntry* CarSlotList::GetEntry(int entry_index) { return &entries[entry_index]; }

// Stores the selection and, when set is nonzero, copies the index to pos as a float.
void CarSlotList::SetSelection(s32 selection, int set) {
    sel = selection;
    if (set) {
        pos = (f32)selection;
    }
}

// Reads slot 0 for the chassis (its base if extreme), using body for a one-car list and trim otherwise.
u32 GetGarageSelectedColor(CarSlotList* slots) { return slots->GetSelColor(); }

// Enter in the truck dialog: accepts an unlocked truck, else plays the error sound. Unused: (see top) the override,
// pad button slots 5 (HOME) and 6 held: rjoy.cpp never sets slot 6, so a locked truck is never accepted.
int ConfirmGarageCar(int) {
    int ok = GetButtonState(GetLastKeyChannel(), 5) && GetButtonState(GetLastKeyChannel(), 6);
    if (ok || gGarageCarPick->list->Unlocked(gGarageCarPick->sel)) {
        return 1;
    }
    SuppressKeySound();
    PlayUISound(kUISoundError);
    return 0;
}

// Unused: (see top) key 0x72 ('r') would come only from the debug keyboard, whose device reads are compiled out
// (keybd.cpp); no pad key map makes it (joy.cpp). It would show one of entries 0 to count - 2, locked ones too.
int PickRandomGarageCar(int) {
    s32 sel = RandomInt(1, gGarageCarPick->count - 1);
    CarSlotList* car_list = gGarageCarPick;
    car_list->sel = sel;
    car_list->ShowCar(car_list->SelectedCar());
    return 0;
}


// CarPick and ColorPick share this setup for the garage list. It looks up the vehicles and their icons,
// then updates the selected car's name, stats panel and colour animation.
CarSlotList::CarSlotList(SessionScreen* list, s32* carClassOut, s32* car, StatPanel* panel, CarUIScreen* ui)
    : SlotStrip(list->Count()) {
    pos = this->sel;
    icons = CarIconTable::Acquire();
    this->list = list;
    this->carClassOut = carClassOut;
    this->car = car;
    this->panel = panel;
    this->ui = ui;
    this->name[0] = 0;
    entries = new ("c_list") CarEntry[count];
    ValueTable* t = LoadValueTable("caricons.val");
    s32 sel = 0;
    for (int i = 0; i < count; i++) {
        CarEntry* e = &entries[i];
        e->vehicle = FindVehicleNamed(this->list->Name(i), 0);
        if (e->vehicle->id == *this->car) {
            sel = i;
        }
        e->extreme = this->list->HasExtreme(i);
        for (int k = 0; k < 2; k++) {
            const char* name = this->list->Name(i);
            if (k == 1 && e->extreme) {
                VehicleInfo* x = FindVehicle(e->vehicle->base);
                if (x->id == *this->car) {
                    sel = i;
                }
                name = x->chassis;
            }
            e->icon[k] = icons->Find(name);
            if (e->icon[k] < 0) {
                GamePanic("mvehicle: can't find %s in caricons.val", name);
            }
        }
        int on = GetVehicleColor(e->vehicle, 0)->extreme && e->extreme;
        SlotAnim* s = &slots[i];
        if (on != s->sel) {
            s->sel = on;
            s->t = FAbs(s->t);
        }
        s->shown = on;
        s->t = 0.0f;
        e->value = 0;
    }
    FreeValueTable(t);
    this->sel = sel;
    pos = sel;
    ShowCar(sel);
    locker = 1;
}


// One car of the car unlock screen: shows entry index of list with the trophy sound, and starts the
// "reveal_car" animation once its model has loaded. The prompts, and the Enter key, come 2 s after the model
// loads, or 20 s after the screen opens.
class UnlockScreen : public UICustomControl {
public:
    // DisplayCarUnlockScreen passes the list, car view, stats and optional color
    // here. The sound is added only if the UI objects were created.
    UnlockScreen(SessionScreen* list, CarUIScreen* ui, StatPanel* panel, u32* color) {
        this->list = list;
        this->ui = ui;
        this->panel = panel;
        this->color = 0;
        if (color) {
            this->color = color;
        }
        model[0] = 0;
        name[0] = 0;
        message[0] = 0;
        title[0] = 0;
        objects = CreateUIObjects();
        if (objects) {
            objects->AddSound("trophy_snd", "a_trophy1.sfx", 0);
            objects->SetSoundVolume("trophy_snd", 1.0f);
        }
    }
    // Deletes the unlock screen's UI objects if they were created.
    virtual ~UnlockScreen(void) {
        if (objects) {
            delete objects;
        }
    }
    // UICustom entry hook for DisplayCarUnlockScreen: unloads any preview
    // model, clears text and reveal state, resets hold to 20 s and hides prompts.
    virtual void Enter(void) {
        ui->UnloadModel();
        shown = -1;
        model[0] = 0;
        name[0] = 0;
        message[0] = 0;
        title[0] = 0;
        wait = 0.0f;
        hold = 20.0f;
        UIHideGroup(kUIGroupPrompts);
        revealed = 0;
    }
    // A new entry: trophy sound, model, name, title and message (CAR_UNLOCKED; an _E, EXTREME_UNLOCKED, in *color);
    // the reveal waits for the model. The stats it sets have no widget in carunlock.lyt.
    virtual void Update(void) {
        if (index >= 0 && index < list->Count()) {
            if (index != shown) {
                shown = index;
                if (objects) {
                    objects->PlaySound("trophy_snd");
                }
                SafeStrCopy(model, list->Name(index), 0x20);
                VehicleInfo* vehicle = FindVehicleNamed(model, 0);
                SafeStrCopy(name, vehicle->display_name, 0x40);
                if (!(vehicle->flags & 2)) {
                    SafeStrCopy(message, "EventPath:CAR_UNLOCKED", 0x80);
                    ui->SetAnim(vehicle->colors[vehicle->default_color]);
                } else {
                    SafeStrCopy(message, "EventPath:EXTREME_UNLOCKED", 0x80);
                    if (color) {
                        ui->SetAnim(*color);
                    } else {
                        ui->SetAnim(vehicle->colors[vehicle->default_color]);
                    }
                }
                const char* text = GetLocalizedString(message);
                if (text != message) {
                    SafeStrCopy(message, text, 0x80);  // 128 bytes including NUL
                }
                SafeStrCopy(title, list->Title(index), 0x80);
                ui->SetShine((vehicle->flags >> 2) & 1);
            }
            if (ui->ModelLoaded()) {
                if (!revealed) {
                    StartSpecialUiAnime("reveal_car");
                }
                revealed = 1;
            } else {
                wait = 2.0f;
            }
        }
        SetPanelCar(panel, model);
        f32 t = wait - GetUIFrameTime();
        wait = MaxF(0.0f, t);
        if (AbsFloat(wait) <= FLT_EPSILON) {
            UIShowGroup(kUIGroupPrompts);
        }
        t = hold - GetUIFrameTime();
        hold = MaxF(0.0f, t);
        if (AbsFloat(hold) <= FLT_EPSILON) {
            UIShowGroup(kUIGroupPrompts);
        }
    }
    // The unlock screen takes Enter when either timer is within epsilon
    // of zero. Otherwise it leaves the key unhandled.
    virtual int Key(int key) {
        if (key == kKeyEnter) {
            if (AbsFloat(wait) <= FLT_EPSILON || AbsFloat(hold) <= FLT_EPSILON) {
                Finish(0);
                return 1;
            }
        }
        return 0;
    }

    SessionScreen* list;      // offset 0x18
    // Paint for an extreme car; 0 shows it in the car's default colour.
    u32* color;            // offset 0x1C
    CarUIScreen* ui;       // offset 0x20
    StatPanel* panel;      // offset 0x24
    // #car_model: chassis of the shown entry.
    char model[0x20];      // offset 0x28
    // #chassis: the car's display name.
    char name[0x40];       // offset 0x48
    // #unlock_msg: the localized CAR_UNLOCKED or EXTREME_UNLOCKED line (EventPath:).
    char message[0x80];    // offset 0x88
    // #title: the entry's title.
    char title[0x80];      // offset 0x108
    // Plays "trophy_snd" (a_trophy1.sfx) for each new entry.
    UIObjectsImpl* objects;    // offset 0x188
    // Entry to show; DisplayCarUnlockScreen sets it before each dialog.
    s32 index;             // offset 0x18C
    // Entry loaded, -1 none.
    s32 shown;             // offset 0x190
    // Seconds left before Enter and the prompts, held at 2 while the model loads.
    f32 wait;              // offset 0x194
    // 20 s from the Enter hook (each car's start), after which the Enter key and the prompts work, model loaded or not.
    f32 hold;              // offset 0x198
    // 1 once "reveal_car" has started.
    u8 revealed;           // offset 0x19C
};

// The car unlock screen: shows every car of `list` in turn ("carunlock.lyt"). Career only: its one caller is
// ShowUnlockedCarsBetweenPoints (evpath.cpp), from RunCareerPath and BrowseCareerEvent.
void DisplayCarUnlockScreen(SessionScreen* list, u32* color) {
    LoadCarClassFile();
    CarStatsInit();
    CarUIScreen ui(1);
    ui.slot = GetLastKeyChannel();
    StatPanel panel;
    panel.Clear();
    UnlockScreen screen(list, &ui, &panel, color);
    MenuItem items[] = {
        MenuItem(0, UIMAP_CONTROL, &screen, 0, 0),
        CaptionItem("#title", screen.title, 0),
        MenuItem("#car_model", UIMAP_MODEL_VIEW, &ui, 0, 0),
        CaptionItem("#car_model", screen.model, 0),
        MenuItem("#car_position", UIMAP_CONTROL, &ui.state, 0, 0),
        CaptionItem("#unlock_msg", screen.message, 0),
        CaptionItem("#chassis", screen.name, 0),
        CaptionItem("#stat_text_1", panel.text[0], 0),
        MenuItem("#stat_art_1", UIMAP_INT, &panel.stats.stats[0].value, 0, 0),
        CaptionItem("#stat_text_2", panel.text[1], 0),
        MenuItem("#stat_art_2", UIMAP_INT, &panel.stats.stats[1].value, 0, 0),
        CaptionItem("#stat_text_3", panel.text[2], 0),
        MenuItem("#stat_art_3", UIMAP_INT, &panel.stats.stats[2].value, 0, 0),
        CaptionItem("#stat_text_4", panel.text[3], 0),
        MenuItem("#stat_custom_4", UIMAP_CONTROL, &panel.bars[3], 0, 0),
        CaptionItem("#stat_text_5", panel.text[4], 0),
        MenuItem("#stat_art_5", UIMAP_INT, &panel.stats.stats[4].value, 0, 0),
        sMenuEnd,
    };
    MenuDesc desc = {"carunlock.lyt", items, 0, 0, 0};
    for (int i = 0; i < list->Count(); i++) {
        screen.index = i;
        UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    }
    CarStatsShutdown();
    FreeCarClassFile();
}

namespace {

// A car-list entry (0x48 bytes).
struct ChassisEntry {
    char name[0x20];      // offset 0x0
    u8 unlocked;          // offset 0x20
    // Chassis of the extreme version; empty unless the list offers it (isExtreme).
    char extreme[0x20];   // offset 0x21
    // 1 when the list offers the extreme version (not that this entry is one).
    u8 isExtreme;         // offset 0x41
    // Unlock screen title, a borrowed pointer.
    const char* title;    // offset 0x44
};

}  // namespace

// The garage's list of cars ("ChassisList"), filled by the callers.
class ChassisList : public SessionScreen {
public:
    // Creates an empty chassis list with room for n entries and a default congratulations title.
    ChassisList(int n) : list(n), title("EventPath:CONGRATULATIONS") {}
    // The dynamic array frees the chassis entries. The title pointers need no cleanup.
    virtual ~ChassisList(void) {}
    // Appends a chassis for vehicle or color selection or for an unlock screen.
    // Stores the special chassis name only when is_extreme is set.
    virtual void Add(const char* name, int a, int is_extreme) {
        ChassisEntry* entry = &list.data[list.count++];
        SafeStrCopy(entry->name, name, sizeof(entry->name));
        entry->unlocked = a;
        entry->isExtreme = is_extreme;
        if (is_extreme) {
            const char* special_chassis = GetSpecialChassis(name);
            SafeStrCopy(entry->extreme, special_chassis, sizeof(entry->extreme));
        } else {
            SafeStrCopy(entry->extreme, "", sizeof(entry->extreme));
        }
        entry->title = title.Get();
    }
    // Replaces one entry's default unlock title with a borrowed text pointer.
    virtual void SetTitle(int i, const char* text) { list[i].title = text; }
    // Counts chassis entries added so far, including locked choices kept in the list.
    virtual int Count(void) { return list.count; }
    // Returns the chassis name for selection and unlock screens. ShowCar may substitute the extreme version.
    virtual const char* Name(int i) { return list[i].name; }
    // Reads the entry's unlock flag for car selection without checking the profile again.
    virtual int Unlocked(int i) { return list[i].unlocked; }
    // Returns the special chassis name shown when the entry offers an extreme version and that version is selected.
    virtual const char* ExtremeName(int i) { return list[i].extreme; }
    // Reports whether this entry offers an extreme version, regardless of which version is selected.
    virtual int HasExtreme(int i) { return list[i].isExtreme; }
    // Returns the default or overridden title for copying into an unlock list or its display.
    virtual const char* Title(int i) { return list[i].title; }

    DynamicSimpleArray<ChassisEntry> list;  // offset 0x4
    // Title each added entry starts with: EventPath:CONGRATULATIONS, localized.
    LocString title;              // offset 0x14
};

// Allocates an empty chassis list of the requested capacity for vehicle, paint or unlock screens.
SessionScreen* CreateChassisList(int n) { return new ("ChassisList") ChassisList(n); }

// Moves the strip a fifth of the way toward the selection and steps each slot
// with UI frame time. CarSlotList uses the same logic in UpdateAnims.
void SlotStrip::Update(void) {
    f32 dt = GetUIFrameTime();
    pos = pos + 0.2f * ((f32)sel - pos);
    for (int i = 0; i < count; i++) {
        SlotAnim* slot_anim = &slots[i];
        slot_anim->Step(dt);
    }
}


// Car list input: Left/Right step through the cars, locked ones too (bumping an end plays the error cue); Up/Down
// switch between the car and its _E (saved per truck) once its slot has settled (its t is a whole number); a car
// whose _E the list does not offer plays the error cue.
int CarPick::Key(int key) {
    s32 sel = this->sel;
    CarEntry* entry = &entries[sel];
    VehicleColor* paint = GetVehicleColor(entry->vehicle, 0);
    // Left/Right step the selected car within 0..count-1; at either end they play UI sound 1 (the error sound).
    switch (key) {
    case kKeyLeft:
        if (sel > 0) {
            s32 n = sel - 1;
            this->sel = n;
            ShowCar(n);
        } else {
            SuppressKeySound();
            PlayUISound(kUISoundError);
        }
        return 1;
    case kKeyRight: {
        s32 n = sel + 1;
        if (n < count) {
            this->sel = n;
            ShowCar(n);
        } else {
            SuppressKeySound();
            PlayUISound(kUISoundError);
        }
        return 1;
    }
    // Up/Down: once slots[sel].t is a whole number, switch between the car and its extreme version; a car with no
    // extreme version in the list plays the error sound.
    case kKeyUp:
    case kKeyDown: {
        u8 extreme = entry->extreme;
        if (extreme) {
            if (NearZero(fmod(AbsFloat(slots[sel].t), 1.0))) {
                paint->extreme = !paint->extreme && extreme;
                ShowCar(SelectedCar());
            } else {
                SuppressKeySound();
            }
        } else {
            SuppressKeySound();
            PlayUISound(kUISoundError);
        }
        return 1;
    }
    }
    return 0;
}

// A car's paint `i`, or white when out of range.
static inline u32 PaintColor(CarEntry* entry, s32 color_index) {
    int ok = color_index >= 0 && color_index < entry->vehicle->num_colors;
    return ok ? entry->vehicle->colors[color_index] : (u32)-1;
}

// Darkens `color` by `tint`: the two tints used here keep it (white, x 255 * 255 / 65536) or make it black.
static inline u32 TintColor(u32 color, u32 tint) {
    int a = tint >> 24;
    int r = (tint >> 16) & 0xFF;
    int g = (tint >> 8) & 0xFF;
    int b = tint & 0xFF;
    return ARGB(0xFF, (int)((color >> 16) & 0xFF) * r * a / 256 / 256, (int)((color >> 8) & 0xFF) * g * g / 256 / 256,
                (int)(color & 0xFF) * b * b / 256 / 256);
}


// Draws car slot `i`: its frame (greyed when locked), for an open _E two stars above and below (full size at the eased
// cursor, shrinking to half one slot away), and the car icon painted with its colour (black when locked).
void CarSlotList::DrawSlot(int i, s32 shown, f32 x, f32 y, f32 w, f32 h, f32 alpha) {
    f32 s, pw;           // the star scale and its width
    f32 v2, u2, v1, u1;  // the icon's texture rectangle
    CarEntry* entry = &entries[i];
    VehicleColor* paint = GetVehicleColor(entry->vehicle, 0);
    u32 color = PaintColor(entry, gGarageSelections.one_car_list ? paint->body : paint->trim);
    if (entry->value) {
        color = entry->value;
    }
    int locked = list->Unlocked(i) == 0;
    int extreme = !locked && list->HasExtreme(i) ? 1 : 0;
    u32 frame = locked ? 0xFF808080 : -1;
    DrawArtPictureRect(art, x, y, 0.0f, w, h, shown && extreme, frame);
    f32 fade = GetWidgetWindowFade();
    if (extreme) {
        for (int k = 0; k < 2; k++) {
            int part = 5;
            if (k == 0) {
                part = 4;
            }
            s = 0.5f + Ramp(alpha, 0.0f, 1.0f) / 2.0f;
            pw = GetPictureWidth(art, part);
            pw *= s;
            f32 s2 = 0.5f + Ramp(alpha, 0.0f, 1.0f) / 2.0f;
            f32 ph = GetArtHeight(art, part);
            ph *= s2;
            int a = Round(255.0f * fade);
            a = a > 0x13F ? 0x13F : a;
            u32 c = (a << 24) | 0xFFFFFF;
            DrawArtPictureRect(art, (x + 0.5f * w) - 0.5f * pw, k == 0 ? y + ph : y - h, 0.0f, pw, ph, part, c);
        }
    }
    int k = MaxI(shown, 0);
    k = k >= 1 ? 1 : k;
    CarIcon* ic = &icons->icons[entry->icon[k]];
    u1 = ic->u1;
    v1 = ic->v1;
    u2 = ic->u2;
    v2 = ic->v2;
    u32 tint = TintColor(color, locked ? 0xFF000000 : -1);
    DrawTexturedQuad(x + 0.5f * (w - 0.8f * w), y - 0.5f * (h - 0.8f * h), 0.8f * w, 0.8f * h, ic->tex, u1, v1, u2, v2,
                     locked ? 0xFF000000 : -1);
    DrawTexturedQuad(x + 0.5f * (w - 0.8f * w), y - 0.5f * (h - 0.8f * h), 0.8f * w, 0.8f * h, ic->overlay, u1, v1, u2,
                     v2, tint);
}


// Draws pictures 0, 3 and 6 of caricona.art in order. Only picture 3 uses the paint color.
void ColorPick::DrawSlot(int i, s32 shown, f32 x, f32 y, f32 w, f32 h, f32 alpha) {
    s32 paint_color = entries[i].value;
    DrawArtPictureRect(art, x, y, 0.0f, w, h, 0, -1);
    GetWidgetWindowFade();
    DrawArtPictureRect(art, x, y, 0.0f, w, h, 3, paint_color);
    DrawArtPictureRect(art, x, y, 0.0f, w, h, 6, -1);
}

// Writes paint index `color` to player slot 0's VehicleColor: body when `i` is 0, else trim (ShowChangedColor).
static inline void SetVehicleColor(VehicleInfo* vehicle, int i, int color) {
    if (i == 0) {
        GetVehicleColor(vehicle, 0)->body = color;
    } else {
        GetVehicleColor(vehicle, 0)->trim = color;
    }
}

// On left or right, ApplyColor writes the selected body or trim
// color again here before refreshing the car and color name.
static inline void ShowChangedColor(ColorPick* cp) {
    VehicleInfo* vehicle = FindVehicleNamed(cp->chassis, 0);
    if (gGarageSelections.one_car_list) {
        SetVehicleColor(vehicle, 0, cp->sel);
    } else {
        SetVehicleColor(vehicle, 1, cp->sel);
    }
    DisplaySelectedColor(cp, vehicle);
}

// Remembers the picked colour as the car's body (one-car list) or trim colour and shows it.
inline void ColorPick::ApplyColor(s32 color_index) {
    VehicleInfo* vehicle = FindVehicleNamed(chassis, 0);
    if (gGarageSelections.one_car_list) {
        GetVehicleColor(vehicle, 0)->body = color_index;
    } else {
        GetVehicleColor(vehicle, 0)->trim = color_index;
    }
    ShowChangedColor(this);
}

// Colour list input: left/right pick the previous/next colour; bumping an end plays the error cue.
int ColorPick::Key(int key) {
    switch (key) {
    case kKeyLeft:
        if (sel > 0) {
            s32 color_index = --sel;
            ApplyColor(color_index);
        } else {
            SuppressKeySound();
            PlayUISound(kUISoundError);
        }
        return 1;
    case kKeyRight:
        if (sel < count - 1) {
            s32 color_index = ++sel;
            ApplyColor(color_index);
        } else {
            SuppressKeySound();
            PlayUISound(kUISoundError);
        }
        return 1;
    }
    return 0;
}


// Each frame (truck and paint lists): sets locker to ui->tint == 0, aims each slot's flip at its _E (switched on and
// offered), animates all slots, and shows the Continue prompt (group 2) only while the selected car is unlocked.
void CarSlotList::Update(void) {
    int on;
    int i;
    locker = ui->tint == 0;
    for (i = 0; i < count; i++) {
        CarEntry* entry = &entries[i];
        on = GetVehicleColor(entry->vehicle, 0)->extreme && entry->extreme;
        SlotAnim* slot_anim = &slots[i];
        if (on != slot_anim->sel) {
            slot_anim->sel = on;
            slot_anim->t = FAbs(slot_anim->t);
        }
    }
    UpdateAnims();
    if (list->Unlocked(sel) == 0) {
        UIHideGroup(kGarageGroupContinue);
    } else {
        UIShowGroup(kGarageGroupContinue);
    }
}


// Draws the slot strip: the backdrop, each slot placed by its distance from the eased cursor and squashed by its
// flip, and the frame.
void SlotStrip::Draw(void) {
    f32 top = gScreenHeight / 2 - 24.0f;
    f32 w = (16.0f / 9.0f) * gScreenWidth / (4.0f / 3.0f);
    DrawTexturedQuad(-0.5f * w, 225.0f, w, 66.0f, tex, 0.0f, 0.0f, 10.0f, 1.0f, -1);
    f32 fade = GetWidgetWindowFade();
    for (int i = 0; i < count; i++) {
        SlotAnim* slot_anim = &slots[i];
        f32 s = 1.0f - FAbs(slot_anim->t);
        s = MinF(s, fade);
        f32 h = 48.0f * s;
        f32 x = 82.5f * (i - pos) - 41.25f;
        f32 y = top - 0.5f * (48.0f * (1.0f - s));
        f32 d = (f32)AbsD(pos - i);
        if (1.0f < d) {
            d = 1.0f;
        }
        d = MaxF(d, 0.0f);
        f32 alpha = 1.0f - d;
        DrawSlot(i, slot_anim->shown, x, y + 5.0f * s, 82.5f, h + 10.0f * s, alpha);
    }
    DrawArtPictureRect(art, -41.25f, 5.0f + top, 0.0f, 82.5f, 58.0f, 2, -1);
}


