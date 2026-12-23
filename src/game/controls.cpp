// Driving controls menu, action bindings and controller defaults.
// What it holds: the driving controls menu and bindings - the control actions table (airlift, alternate
// reverse, braking...), defaults and per-controller resets, and the ControlsTable menu that shows them.
// Main functions: ShowControlsMenu, InitDrivingOptions, ResetControls.
// Talks to: options, inputbind, ident, uiapi, widgets, physdriver.
#include "game/options.h"
#include "game/mem.h"
#include <string.h>
#include "game/binding.h"
#include "game/common.h"
#include "game/controls.h"
#include "game/league.h"
#include "game/ident.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/menucaption.h"
#include "game/halfblack.h"
#include "game/menuwidget_inl.h"


// The text table the controls table derives from (uitable.cpp).
#include "game/uitable.h"
#include "game/keycode.h"
#include "game/physdriver.h"
#include "game/rjoy.h"
#include "game/strcopy.h"

extern "C" {
struct ControlActionInfoFields {
    const char* displayName;
    const char* key;
};
struct ControlActionDescriptorFields {
    const char* key;
    const char* defaultValue;
};
struct ControlKeyDefaultFields {
    const char* key;
    const char* value;
};

const char* gNothingText = "(nothing)";

// Every control action: the name shown and the option key.
extern const ControlActionInfoFields all_controls[29] = {
    {"Airlift", "airlift"},
    {"Alternate Reverse", "alt_reverse"},
    {"Braking 2", "braking"},
    {"Braking 1", "braking2"},
    {"Car Info", "car_info"},
    {"Change Camera", "view"},
    {"Digital Braking", "dig_braking"},
    {"Digital Throttle", "dig_throttle"},
    {"Downshift", "downshift"},
    {"Emergency Brake", "e_brake"},
    {"Hold/Special", "horn"},
    {"Look-Back Control", "look_back"},
    {"Look Left", "look_left"},
    {"Look Right", "look_right"},
    {"Mirror Control", "mirror_control"},
    {"Pitch Down", "pitch_down"},
    {"Pitch Up", "pitch_up"},
    {"Race Info", "race_info"},
    {"Reverse", "reverse"},
    {"Roll Left", "roll_left"},
    {"Roll Right", "roll_right"},
    {"Steer Left", "steer_left"},
    {"Steer Left", "steer2_left"},
    {"Steer Right", "steer_right"},
    {"Steer Right", "steer2_right"},
    {"Throttle 2", "throttle"},
    {"Throttle 1", "throttle2"},
    {"Upshift", "upshift"},
    {"Help", "help"},
};
// Default binding of each action that has one, as the text the binding option stores.
extern const ControlActionDescriptorFields gDefaultControls[17] = {
    {"steer_left", "Joy Left"},
    {"steer_right", "Joy Right"},
    {"throttle", "Button 1"},
    {"braking", "Button 2"},
    {"throttle2", ""},
    {"braking2", ""},
    {"reverse", ""},
    {"e_brake", ""},
    {"airlift", ""},
    {"pitch_up", "Joy Down"},
    {"pitch_down", "Joy Up"},
    {"roll_left", "JB Left"},
    {"roll_right", "JB Right"},
    {"horn", "Button 5"},
    {"look_back", ""},
    {"view", "Button 4"},
    {"help", "Button 5"},
};
// Default values of the non-binding controller options.
extern const ControlKeyDefaultFields gDefaultControlOptions[8] = {
    {"digital_throttle", "false"},
    {"digital_braking", "false"},
    {"rumble", "true"},
    {"steer_dead_spot", "0.05"},
    {"nonlinear_steering", "1.0"},
    {"steer_dampening", "0.0"},
    {"brake_overshoot", "0.1"},
    {"throttle_overshoot", "0.35"},
};

typedef int ControlValueTableHandle;
extern int gControllerConfig;
extern int gSavedControllerCount;
extern int gSavedPlayerControllers[4];
extern int gControlsController;
extern int gSelectedControl;
// The controls screen's table: a UITable (18 rows, 2 columns) plus the controller it edits. Names unproven.
class ControlsTable : public UITable {
public:
    ControlsTable(int controller);
    ~ControlsTable(void) {}
    int controller;     // offset 0x30
    PhysDriver* inputConfig;  // offset 0x34
};
extern const int gControlsTableWidths[2];
extern const char* gNothingText;

extern ControlsTable* gControlsTable;
extern const char* gControllerConfigNames[];



void ResetControls(int controller, int reset, int write);
void FillControlsTable(ControlsTable* self);
void UnhighlightControlsRow(ControlsTable* self, int selectedRow);
void HighlightControlsRow(ControlsTable* self, int selectedRow);
void UpdateControlChoiceLabel(void* pointer);
int GetControlCount(void*);


void SetOrSyncOptionBool(ControlValueTableHandle object, const char* key, bool value, int write);

// Snapshot/restore controller assignments, bounded by the saved controller count.
void SaveControllerAssignments(void);
void RestoreControllerAssignments(void);
void ResetControlsToDefault(void);
int HandleResetControls(int);

int SelectPrevControl(int);
int SelectNextControl(int);

// The controller-type option cycler on the controls menu (vtable __vt__20ControlsChoiceFields: the MenuWidget base virtuals plus
// these): steps through the control types GetControlCount counts, -1 = none.
class ControlsChoiceFields : public MenuWidget {
public:
    ControlsChoiceFields(const Binding* value);
    virtual ~ControlsChoiceFields(void) {}
    virtual const char* Current(void);
    virtual void Prev(void);
    virtual void Next(void);
    int selected;
    char label[20];
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char CheckChoiceSize[sizeof(ControlsChoiceFields) == 0x28 ? 1 : -1];
#endif
void StepControlsChoice(ControlsChoiceFields* self, int direction);
void GetControlChoiceBinding(ControlsChoiceFields* self, Binding* out);
}



extern "C" {

void HighlightControlsRow(ControlsTable* self, int selectedRow);
void UnhighlightControlsRow(ControlsTable* self, int selectedRow);
void UpdateControlChoiceLabel(void* pointer);


extern const ControlActionDescriptorFields gDefaultControls[17];
ControlActionInfoFields* get_control_info(const char* key);
typedef ControlValueTableHandle (*ControlConfigMapGetter)(void*);


void FillControlsTable(ControlsTable* self);


// Definitions are deliberately ordered by the original section layout.
// Zero-storage offsets are recovered; string/descriptor placement still needs
// whole-unit qualification. The choice method table remains external.
int gSavedPlayerControllers[4];                     // .bss +0x18
int gControllerConfig;
ControlsTable* gControlsTable;
int gSelectedControl;
PhysDriver* gControlsDriver;
int gControlsController;


extern const ControlActionInfoFields all_controls[29];
extern const ControlKeyDefaultFields gDefaultControlOptions[8];
ControlActionDescriptorFields* FindDefaultControl(const char* key);

// Reading a missing boolean creates it from the supplied byte default. The five
// returned bytes are intentionally unused here; materialization is the effect.

void ResetControls(int controller, int reset, int write);

ControlActionInfoFields* get_control_info(const char* key);
ControlActionDescriptorFields* FindDefaultControl(const char* key);



}


extern "C" {




// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
int ShowControlPopup(int);


int ShowControlPopup(int);


// The pointer-table contents come from the game's data.

extern const int gControlsTableWidths[2] = {20, 20};


}

int gSavedControllerCount = -1;

// Definitions ordered by original owning identities, not ordinal pairing.
// Shows the controls table for one controller, with row selection, a popup per row and key 0x6F to reset; saves and
// restores the player controllers around it.
extern "C" void ShowControlsMenu(int controller) {
    gControlsController = controller;
    SaveControllerAssignments();
    LeagueSetPlayerCount(1);
    SetPlayerController(controller, 0);
    ResetPhysicsFlagsAndState();
    gControlsDriver = GetOrCreatePhysDriver(FindDriverIndex(controller));
    ControlsTable table(controller);
    gControlsTable = &table;
    MenuItem items[] = {
        MenuItem("control", 13, &table, 0, 0),
        MenuItem("input", 13, &table, 1, 0),
        MenuItem(kKeyDown, 0, SelectNextControl),
        MenuItem(kKeyUp, 0, SelectPrevControl),
        MenuItem(kKeyEnter, 0, ShowControlPopup),
        MenuItem(kKeyEscape, -1),
        MenuItem(0x6F, 0, HandleResetControls),
        CaptionItem("#controller_name", GetControllerSocketName(controller), 0),
        CaptionItem("#profile_name", IdentGetSlotName(IdentGetCurrentSlot()), 0),
        sMenuEnd
    };
    MenuDesc desc = {"controltab.lyt", 0, 0, 0, 0};
    desc.items = items;
    gSelectedControl = 0;
    HighlightControlsRow(gControlsTable, 0);
    UIDoMappedDialog(&desc, -999, -999, 1);
    FreePhysDrivers();
    RestoreControllerAssignments();
}

extern "C" int GetControllerConfig(void) { return gControllerConfig; }

extern "C" void SetControllerConfig(int value) { gControllerConfig = value; }

// Creates the driving options (auto_shifting, arc_stability_help, arcade_braking_help, hardcore_mode, draft_meter)
// with defaults in option tables 12 to 15 and 16.
extern "C" void InitDrivingOptions(void) {
    for (int i = 0; i < 5; i++) {
        ControlValueTableHandle table = i < 4 ? i + 12 : 16;
        bool autoShifting = 1, stabilityHelp = 1, brakingHelp = 0, hardcore = 0, draftMeter = 1;
        SyncOptionBool(table, "auto_shifting", &autoShifting);
        SyncOptionBool(table, "arc_stability_help", &stabilityHelp);
        SyncOptionBool(table, "arcade_braking_help", &brakingHelp);
        SyncOptionBool(table, "hardcore_mode", &hardcore);
        SyncOptionBool(table, "draft_meter", &draftMeter);
    }
}

// Resets the bindings of the 4 controllers and then applies the changes for the current controller configuration (0
// to 3).
extern "C" void ResetAllControls(void) {
    ResetPlayerPads();
    for (int controller = 0; controller < 4; controller++) {
        ResetControls(controller, 1, 0);
        switch (GetControllerConfig()) {
        case 0:
            SetRemoteHorizontalGrip(1);
            SetOptionString(controller + 8, "horn", "POV Any");
            SetOptionString(controller + 8, "horn2", "");
            SetOptionString(controller + 8, "roll_left", "");
            SetOptionString(controller + 8, "roll_right", "");
            break;
        case 2:
            DebugPrint("MCM_NES_GRIP_DPAD_STEER is an obsolete controller configuration");
            SetRemoteHorizontalGrip(1);
            SetOptionString(controller + 8, "steer_left", "POV Left");
            SetOptionString(controller + 8, "steer_right", "POV Right");
            SetOptionString(controller + 8, "roll_left", "Joy Left");
            SetOptionString(controller + 8, "roll_right", "Joy Right");
            SetOptionString(controller + 8, "horn", "Button 2");
            SetOptionString(controller + 8, "braking", "Button 3");
            break;
        case 3:
            DebugPrint("MCM_REMOTE_GRIP_DPD_STEER is an obsolete controller configuration");
            SetRemoteHorizontalGrip(0);
            SetOptionString(controller + 8, "braking", "POV Back");
            SetOptionString(controller + 8, "horn", "Button 2");
            SetOptionString(controller + 8, "view", "Button 5");
            SetOptionString(controller + 8, "pitch_up", "JB Up");
            SetOptionString(controller + 8, "pitch_down", "JB Down");
            break;
        case 1:
            SetRemoteHorizontalGrip(0);
            SetOptionString(controller + 8, "steer_left", "JB Left");
            SetOptionString(controller + 8, "steer_right", "JB Right");
            SetOptionString(controller + 8, "pitch_up", "JB Up");
            SetOptionString(controller + 8, "pitch_down", "JB Down");
            SetOptionString(controller + 8, "roll_left", "");
            SetOptionString(controller + 8, "roll_right", "");
            SetOptionString(controller + 8, "braking", "POV Back");
            SetOptionString(controller + 8, "horn", "Button 2");
            SetOptionString(controller + 8, "view", "Button 5");
            break;
        default:
            GamePanic("mcontroller: unhandled controller mode %d", GetControllerConfig());
            break;
        }
    }
}

// Explicit retention scaffolding; no historical body identity asserted.
void MenuDoAdvanceCareerControls(void) {
    DebugPrint("MenuDoAdvanceCareerControls: Shouldn't this function do something?");
}

extern "C" void SetOrSyncOptionBool(ControlValueTableHandle object, const char* key, bool value, int write) {
    bool byteDefault = value;
    if (write) SetOptionBooleanValue(object, key, value);
    else SyncOptionBool(object, key, &byteDefault);
}

// Writes each action's default binding (an empty one for actions with no default) and the default option values. With
// reset 0 an existing binding is kept when it can be read.
extern "C" void ResetControls(int controller, int reset, int write) {
Binding input;
ControlValueTableHandle table;
input.pad = controller;
input.latched = 0;
table = controller + 8;
for (int i = 0; i < 29; i++) {
    const ControlActionDescriptorFields* defaults = FindDefaultControl(all_controls[i].key);
    if (defaults) {
        input.type = 0;
        if (!reset) SaveInputBinding(&input, all_controls[i].key, table);
        if (input.type == 0) SetOptionString(table, all_controls[i].key, defaults->defaultValue);
    } else
        SetOptionString(table, all_controls[i].key, "");
}
    for (int i = 0; i < 8; i++) {
        SetOptionString(table, gDefaultControlOptions[i].key, gDefaultControlOptions[i].value);
    }
    SetOrSyncOptionBool(table, "force_feedback", 1, write);
}

// Remembers which controller each player uses.
extern "C" void SaveControllerAssignments(void) {
    gSavedControllerCount = LeagueGetPlayerCount();
    for (int i = 0; i < gSavedControllerCount; i++) {
        gSavedPlayerControllers[i] = GetPlayerController(i);
    }
}

extern "C" void RestoreControllerAssignments(void) {
    LeagueSetPlayerCount(gSavedControllerCount);
    for (int i = 0; i < gSavedControllerCount; i++) {
        SetPlayerController(gSavedPlayerControllers[i], i);
    }
    gSavedControllerCount = -1;
}

// The all_controls entry for the key; a missing key is a fatal error.
extern "C" ControlActionInfoFields* get_control_info(const char* key) {
    for (int i = 0; i < 29; i++) {
        if (!strcasecmp(all_controls[i].key, key)) return (ControlActionInfoFields*)&all_controls[i];
    }
    GamePanic("get_control_info: %s was not found in all_controls.", key);
    return 0;
}

extern "C" ControlActionDescriptorFields* FindDefaultControl(const char* key) {
    for (int i = 0; i < 17; i++) {
        if (!strcasecmp(gDefaultControls[i].key, key)) return (ControlActionDescriptorFields*)&gDefaultControls[i];
    }
    return 0;
}

extern "C" void ResetControlsToDefault(void) {
    ResetControls(gControlsController, 1, 1);
    FillControlsTable(gControlsTable);
}

// Opens the binding popup for the selected row; the rows from 17 on reset the controls to default instead.
extern "C" int ShowControlPopup(int) {
    if (gSelectedControl >= 17) {
        ResetControlsToDefault();
        return 0;
    }
    Binding initial;
    initial.pad = gControlsController;
    initial.latched = 0;
    ControlValueTableHandle table = gControlsDriver->OptionSection();
    SaveInputBinding(&initial, gDefaultControls[gSelectedControl].key, table);
    ControlsChoiceFields choice(&initial);
    MenuItem items[] = {
        MenuItem("#title", 3, gControlsTable->Get(gSelectedControl, 0, 0), 0, 0),
        MenuItem("#input", 16, 0, (MenuArg)&choice, 0),
        MenuItem(kKeyEscape, -1),
        MenuItem(kKeyEnter, -2),
        sMenuEnd
    };
    MenuDesc desc = {"controlpop.lyt", 0, 0, 0, 0};
    desc.items = items;
    if (UIDoMappedDialog(&desc, -999, -999, 1) != -1) {
        Binding selected;
        selected.pad = gControlsController;
        selected.latched = 0;
        GetControlChoiceBinding(&choice, &selected);
        table = gControlsDriver->OptionSection();
        SaveBinding(&selected, gDefaultControls[gSelectedControl].key, table);
        FillControlsTable(gControlsTable);
        InitDriverInput();
    }
    return 0;
}

extern "C" int HandleResetControls(int) {
    ResetControlsToDefault();
    return 0;
}

// Moves the selected row up, wrapping at the start of the table.
extern "C" int SelectPrevControl(int) {
    UnhighlightControlsRow(gControlsTable, gSelectedControl);
    int columns = gControlsTable->used;
    gSelectedControl = (columns + gSelectedControl - 1) % columns;
    HighlightControlsRow(gControlsTable, gSelectedControl);
    return 0;
}

// Moves the selected row down, wrapping at the end of the table.
extern "C" int SelectNextControl(int) {
    UnhighlightControlsRow(gControlsTable, gSelectedControl);
    gSelectedControl = (gSelectedControl + 1) % gControlsTable->used;
    HighlightControlsRow(gControlsTable, gSelectedControl);
    return 0;
}

ControlsTable::ControlsTable(int controller) : UITable(18, 2, gControlsTableWidths) {
    this->controller = controller;
    inputConfig = GetOrCreatePhysDriver(FindDriverIndex(controller));
    FillControlsTable(this);
}

extern "C" void HighlightControlsRow(ControlsTable* self, int selectedRow) {
    if (selectedRow >= 0 && selectedRow < self->used) {
        int column = self->cols;
        while (column-- > 0) {
            const char* text = self->Get(selectedRow, column, 0);
            self->Set(selectedRow, column, text, 1);
        }
    }
}

extern "C" void UnhighlightControlsRow(ControlsTable* self, int selectedRow) {
    if (selectedRow >= 0 && selectedRow < self->used) {
        int column = self->cols;
        while (column-- > 0) {
            const char* text = self->Get(selectedRow, column, 0);
            self->Set(selectedRow, column, text, 0);
        }
    }
}

// Fills the table with the 17 actions of gDefaultControls (the name and the current binding, or "(nothing)"), and a
// final "Restore Defaults" row (18 rows).
extern "C" void FillControlsTable(ControlsTable* self) {
    self->Clear();
    Binding input;
    input.pad = self->controller;
    input.latched = 0;
    for (int row = 0; row < 17; row++) {
        const char* title = get_control_info(gDefaultControls[row].key)->displayName;
        self->Set(row, 0, title, 0);
        // The original calls the configuration object's virtual slot +0x70.
        // Its class name and the map's concrete type are deliberately unknown.
        ControlValueTableHandle map = self->inputConfig->OptionSection();
        SaveInputBinding(&input, gDefaultControls[row].key, map);
        char text[20];
        if (input.type == 0) {
            SafeStrCopy(text, gNothingText, 20);
        } else GetBindingText(text, 20, &input);
        self->Set(row, 1, text, 0);
    }
    self->Set(17, 0, "Restore Defaults", 0);
}

extern "C" void UpdateControlChoiceLabel(void* pointer) {
    ControlsChoiceFields* self = (ControlsChoiceFields*)pointer;
    if (self->selected == -1) {
        SafeStrCopy(self->label, gNothingText, 20);
    } else {
        Binding input;
        input.pad = 0;
        input.latched = 0;
        BindInputByIndex(&input, self->selected);
        GetBindingText(self->label, 20, &input);
    }
}

extern "C" void StepControlsChoice(ControlsChoiceFields* self, int direction) {
    int count = GetControlCount(self) + 1;
    int next = count + direction;
    ++self->selected;
    self->selected = (self->selected + next) % count - 1;
    UpdateControlChoiceLabel(self);
}

ControlsChoiceFields::ControlsChoiceFields(const Binding* value) {
    selected = -1;
    int i = GetControlCount(this);
    while (i-- > 0) {
        Binding candidate;
        candidate.pad = 0;
        candidate.latched = 0;
        BindInputByIndex(&candidate, i);
        if (candidate.type == value->type && candidate.bits == value->bits) selected = i;
    }
    UpdateControlChoiceLabel(this);
}

extern "C" void GetControlChoiceBinding(ControlsChoiceFields* self, Binding* out) {
    if (self->selected == -1) {
        out->type = 0;
        return;
    }
    BindInputByIndex(out, self->selected);
}

extern "C" const char* GetControllerConfigName(int index) { return gControllerConfigNames[index]; }

const char* ControlsChoiceFields::Current(void) { return label; }

void ControlsChoiceFields::Next(void) { StepControlsChoice(this, 1); }

void ControlsChoiceFields::Prev(void) { StepControlsChoice(this, -1); }

extern "C" {
const char* gControllerConfigNames[] = {"NES Grip", "Remote Grip", "NES Grip (DPAD Steer)", "Remote Grip (DPD Steer)"};
}
