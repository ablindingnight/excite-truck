// Driving controls are reset when the front end finishes trying to load the save. Each of four
// player slots gets the controller with the same number. Reset rewrites 29 bindings per controller,
// leaving actions without defaults blank. It also resets eight settings including rumble and steering
// response, but preserves an existing force feedback choice.
// The horizontal preset binds any direction on the D-pad to boost under the name "horn". It clears
// both roll bindings and the second boost binding. Its request for a sideways grip does nothing.
// Missing settings for each player and the career profile default to automatic shifting, stability
// help and the draft meter on, with braking help and hardcore mode off.
// Unused: the binding editor. The old options screen has no caller and Versus truck selection never
// requests it. It needs controltab.lyt, which is missing, to list 17 bindings and Restore Defaults.
// Talks to: mmain, league, options, rjoy, inputbind, physdriver, mroll, uioptions, uiapi.
#include "game/options.h"
#include "game/mem.h"
#include <string.h>
#include "game/binding.h"
#include "game/common.h"
#include "game/inputbind.h"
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

struct ControlActionInfoFields {
    // Row label in the controls table; never shown, as that screen never opens.
    const char* displayName;
    // Option key the action's binding is stored under.
    const char* key;
};
struct ControlActionDescriptorFields {
    // The action's option key, which FindDefaultControl looks up.
    const char* key;
    // Binding text ResetControls writes for the action; empty for none.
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
// The controls screen's table: a UITable (18 rows, 2 columns) plus the controller it edits.
class ControlsTable : public UITable {
public:
    ControlsTable(int controller);
    // Unused controls table. The local table would run its base destructor when ShowControlsMenu returns.
    ~ControlsTable(void) {}
    void Fill(void);
    void HighlightRow(int selectedRow);
    void UnhighlightRow(int selectedRow);
    int controller;     // offset 0x30
    // Unused screen: the controller's PhysDriver, whose option section Fill reads bindings from.
    PhysDriver* inputConfig;  // offset 0x34
};
extern const char* gNothingText;

extern const char* gControllerConfigNames[];



void ResetControls(int controller, int reset, int write);


void SetOrSyncOptionBool(ControlValueTableHandle object, const char* key, bool value, int write);

// Snapshot/restore controller assignments, bounded by the saved controller count.
void SaveControllerAssignments(void);
void RestoreControllerAssignments(void);
void ResetControlsToDefault(void);
int HandleResetControls(int);

int SelectPrevControl(int);
int SelectNextControl(int);

// Unused binding picker. The MenuWidget subclass cycles through the 21 input aliases and -1 for no binding.
class ControlsChoiceFields : public MenuWidget {
public:
    ControlsChoiceFields(const Binding* value);
    // Unused binding popup. Its stack choice needs no cleanup beyond the menu widget destructor.
    virtual ~ControlsChoiceFields(void) {}
    virtual const char* Current(void);
    virtual void Prev(void);
    virtual void Next(void);
    void UpdateControlLabel(void);
    void Step(int direction);
    void GetControlBinding(Binding* out);
    // Unused popup: input alias index 0 to 20 being shown, or -1 for no binding.
    int selected;
    // Unused popup: text for the selected input, returned by Current.
    char label[20];
};
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char CheckChoiceSize[sizeof(ControlsChoiceFields) == 0x28 ? 1 : -1];
#endif

extern const ControlActionDescriptorFields gDefaultControls[17];
ControlActionInfoFields* get_control_info(const char* key);
typedef ControlValueTableHandle (*ControlConfigMapGetter)(void*);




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


// MenuItem: game/menuitem.h.
// MenuDesc: game/menuitem.h.
int ShowControlPopup(int);


int ShowControlPopup(int);


// The pointer-table contents come from the game's data.

extern const int gControlsTableWidths[2] = {20, 20};

int gSavedControllerCount = -1;

// Unused: would save the player count and controller numbers, set up one driver and request controltab.lyt.
// The layout is missing. Even on a normal return only the count would be restored from the saved values.
void ShowControlsMenu(int controller) {
    gControlsController = controller;
    SaveControllerAssignments();
    LeagueSetPlayerCount(1);
    SetPlayerController(controller, 0);
    ResetPhysDrivers();
    gControlsDriver = GetOrCreatePhysDriver(FindDriverIndex(controller));
    ControlsTable table(controller);
    gControlsTable = &table;
    MenuItem items[] = {
        MenuItem("control", 13, &table, 0, 0),
        MenuItem("input", 13, &table, 1, 0),
        MenuItem(kKeyDown, 0, SelectNextControl),
        MenuItem(kKeyUp, 0, SelectPrevControl),
        MenuItem(kKeyEnter, 0, ShowControlPopup),
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(0x6F, 0, HandleResetControls),
        CaptionItem("#controller_name", GetControllerSocketName(controller), 0),
        CaptionItem("#profile_name", IdentGetSlotName(IdentGetCurrentSlot()), 0),
        sMenuEnd
    };
    MenuDesc desc = {"controltab.lyt", items, 0, 0, 0};
    gSelectedControl = 0;
    gControlsTable->HighlightRow(0);
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
    FreePhysDrivers();
    RestoreControllerAssignments();
}

// Returns the controller preset. It stays zero, so reset uses the first preset and the stick debug test fails.
int GetControllerConfig(void) { return gControllerConfig; }

// Unused kiosk setter. Its only caller would select preset zero just before resetting the controls.
void SetControllerConfig(int value) { gControllerConfig = value; }

// Supply defaults for missing driving options in PLAYER0 through PLAYER3 and PLAYER_CAREER.
void InitDrivingOptions(void) {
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

// Pair each player with the same-numbered controller and apply the defaults followed by the horizontal preset.
void ResetAllControls(void) {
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

// Unused: this placeholder would leave the career controls unchanged.
void MenuDoAdvanceCareerControls(void) {
    DebugPrint("MenuDoAdvanceCareerControls: Shouldn't this function do something?");
}

// Writes the supplied boolean when requested. Otherwise only a missing option receives the supplied default.
void SetOrSyncOptionBool(ControlValueTableHandle object, const char* key, bool value, int write) {
    bool byteDefault = value;
    if (write) SetOptionBooleanValue(object, key, value);
    else SyncOptionBool(object, key, &byteDefault);
}

// Both callers request a full reset. Write all bindings and eight controller settings. The front end preserves
// an existing force_feedback value. The unused editor would turn it on.
void ResetControls(int controller, int reset, int write) {
Binding input;
ControlValueTableHandle table;
input.pad = controller;
input.latched = 0;
table = controller + 8;  // offset from the CONTROL section
for (int i = 0; i < 29; i++) {
    const ControlActionDescriptorFields* defaults = FindDefaultControl(all_controls[i].key);
    if (defaults) {
        input.type = 0;
        if (!reset) LoadInputBinding(&input, all_controls[i].key, table);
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
void SaveControllerAssignments(void) {
    gSavedControllerCount = LeagueGetPlayerCount();
    for (int i = 0; i < gSavedControllerCount; i++) {
        gSavedPlayerControllers[i] = GetPlayerController(i);
    }
}

// ShowControlsMenu restores the player count here. SetPlayerController uses
// the loop index for both slot and value, ignoring the saved controller.
void RestoreControllerAssignments(void) {
    LeagueSetPlayerCount(gSavedControllerCount);
    for (int i = 0; i < gSavedControllerCount; i++) {
        SetPlayerController(gSavedPlayerControllers[i], i);
    }
    gSavedControllerCount = -1;
}

// The all_controls entry for the key; a missing key is a fatal error.
ControlActionInfoFields* get_control_info(const char* key) {
    for (int i = 0; i < 29; i++) {
        if (!strcasecmp(all_controls[i].key, key)) return (ControlActionInfoFields*)&all_controls[i];
    }
    GamePanic("get_control_info: %s was not found in all_controls.", key);
    return 0;
}

// Case-insensitively searches gDefaultControls[0..16] for key and returns the matching entry or null.
ControlActionDescriptorFields* FindDefaultControl(const char* key) {
    for (int i = 0; i < 17; i++) {
        if (!strcasecmp(gDefaultControls[i].key, key)) return (ControlActionDescriptorFields*)&gDefaultControls[i];
    }
    return 0;
}

// Unused controls menu. Would restore the selected controller's defaults and refill the table.
void ResetControlsToDefault(void) {
    ResetControls(gControlsController, 1, 1);
    gControlsTable->Fill();
}

// Unused: the last row would reset the bindings. The other rows would open controlpop.lyt.
int ShowControlPopup(int) {
    if (gSelectedControl >= 17) {
        ResetControlsToDefault();
        return 0;
    }
    Binding initial;
    initial.pad = gControlsController;
    initial.latched = 0;
    ControlValueTableHandle table = gControlsDriver->OptionSection();
    LoadInputBinding(&initial, gDefaultControls[gSelectedControl].key, table);
    ControlsChoiceFields choice(&initial);
    MenuItem items[] = {
        MenuItem("#title", UIMAP_TEXT, gControlsTable->Get(gSelectedControl, 0, 0), 0, 0),
        MenuItem("#input", 16, 0, (MenuArg)&choice, 0),
        MenuItem(kKeyEscape, kUIDialogBack),
        MenuItem(kKeyEnter, kUIDialogOk),
        sMenuEnd
    };
    MenuDesc desc = {"controlpop.lyt", items, 0, 0, 0};
    if (UIDoMappedDialog(&desc, kUICentred, kUICentred, 1) != kUIDialogBack) {
        Binding selected;
        selected.pad = gControlsController;
        selected.latched = 0;
        choice.GetControlBinding(&selected);
        table = gControlsDriver->OptionSection();
        SaveBinding(&selected, gDefaultControls[gSelectedControl].key, table);
        gControlsTable->Fill();
        InitDriverInput();
    }
    return 0;
}

// Unused controls menu. Would reset the selected controller to defaults, refresh the table and return zero.
int HandleResetControls(int) {
    ResetControlsToDefault();
    return 0;
}

// Moves the selected row up, wrapping at the start of the table.
int SelectPrevControl(int) {
    gControlsTable->UnhighlightRow(gSelectedControl);
    int columns = gControlsTable->used;
    gSelectedControl = (columns + gSelectedControl - 1) % columns;
    gControlsTable->HighlightRow(gSelectedControl);
    return 0;
}

// Moves the selected row down, wrapping at the end of the table.
int SelectNextControl(int) {
    gControlsTable->UnhighlightRow(gSelectedControl);
    gSelectedControl = (gSelectedControl + 1) % gControlsTable->used;
    gControlsTable->HighlightRow(gSelectedControl);
    return 0;
}

// Finds or creates the controller's driver and fills 17 binding rows followed by Restore Defaults.
ControlsTable::ControlsTable(int controller) : UITable(18, 2, gControlsTableWidths) {
    this->controller = controller;
    inputConfig = GetOrCreatePhysDriver(FindDriverIndex(controller));
    Fill();
}

// Marks every cell of the newly selected controls row with flag 1
// and keeps the existing text. An out-of-range row is ignored.
void ControlsTable::HighlightRow(int selectedRow) {
    if (selectedRow >= 0 && selectedRow < used) {
        int column = cols;
        while (column-- > 0) {
            const char* text = Get(selectedRow, column, 0);
            Set(selectedRow, column, text, 1);
        }
    }
}

// Clears the highlight flag on every cell of the old controls row
// before the selection moves. The cell text stays the same.
void ControlsTable::UnhighlightRow(int selectedRow) {
    if (selectedRow >= 0 && selectedRow < used) {
        int column = cols;
        while (column-- > 0) {
            const char* text = Get(selectedRow, column, 0);
            Set(selectedRow, column, text, 0);
        }
    }
}

// Fills the table with the 17 actions of gDefaultControls (the name and the current binding, or "(nothing)"), and a
// final "Restore Defaults" row (18 rows).
void ControlsTable::Fill(void) {
    Clear();
    Binding input;
    input.pad = controller;
    input.latched = 0;
    for (int row = 0; row < 17; row++) {
        const char* title = get_control_info(gDefaultControls[row].key)->displayName;
        Set(row, 0, title, 0);
        ControlValueTableHandle map = inputConfig->OptionSection();
        LoadInputBinding(&input, gDefaultControls[row].key, map);
        char text[20];
        if (input.type == 0) {
            SafeStrCopy(text, gNothingText, 20);
        } else GetBindingText(text, 20, &input);
        Set(row, 1, text, 0);
    }
    Set(17, 0, "Restore Defaults", 0);
}

// Sets label to the binding text of input index selected (bound on pad 0), or to gNothingText when selected is -1.
void ControlsChoiceFields::UpdateControlLabel(void) {
    if (selected == -1) {
        SafeStrCopy(label, gNothingText, 20);
    } else {
        Binding input;
        input.pad = 0;
        input.latched = 0;
        BindInputByIndex(&input, selected);
        GetBindingText(label, 20, &input);
    }
}

// Wraps selected by direction across -1..GetBindingAliasCount(this) - 1 and refreshes the label.
void ControlsChoiceFields::Step(int direction) {
    int count = GetBindingAliasCount(this) + 1;
    selected++;
    selected = (selected + (count + direction)) % count - 1;
    UpdateControlLabel();
}

// Starts the cycler on the lowest input index whose binding has value's type and bits (-1 if none) and sets the label.
ControlsChoiceFields::ControlsChoiceFields(const Binding* value) {
    selected = -1;
    int i = GetBindingAliasCount(this);
    while (i-- > 0) {
        Binding candidate;
        candidate.pad = 0;
        candidate.latched = 0;
        BindInputByIndex(&candidate, i);
        if (candidate.type == value->type && candidate.bits == value->bits) selected = i;
    }
    UpdateControlLabel();
}

// ShowControlPopup gets only type zero for selection -1. Other selections
// go to BindInputByIndex.
void ControlsChoiceFields::GetControlBinding(Binding* out) {
    if (selected == -1) {
        out->type = 0;
        return;
    }
    BindInputByIndex(out, selected);
}

// Unused label lookup. Would index four grip names without a bounds check.
const char* GetControllerConfigName(int index) { return gControllerConfigNames[index]; }

// Unused binding popup. Returns the stored label for the selected input or the no-binding text.
const char* ControlsChoiceFields::Current(void) { return label; }

// Unused binding popup. Advances through 21 inputs, wrapping input 20 to no binding and updating the label.
void ControlsChoiceFields::Next(void) { Step(1); }

// Unused binding popup. Steps back through 21 inputs, wrapping no binding to input 20 and updating the label.
void ControlsChoiceFields::Prev(void) { Step(-1); }

const char* gControllerConfigNames[] = {"NES Grip", "Remote Grip", "NES Grip (DPAD Steer)", "Remote Grip (DPD Steer)"};
