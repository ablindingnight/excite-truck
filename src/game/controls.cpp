// Track B2 full-body draft from original assembly; data qualification incomplete. External declarations identify
// unresolved code and storage; this TU is not registered or linked into the game.
#include "game/common.h"
#include "game/menu.h"
#include "game/menuwidget_inl.h"

int IdentGetCurrentSlot(void);
const char* IdentGetSlotName(int);

// The text table the controls table derives from (uitable.cpp).
#include "game/uitable.h"

extern "C" {
struct ControlActionInfoFields { const char* displayName; const char* key; };
struct ControlActionDescriptorFields { const char* key; const char* defaultValue; };
struct ControlKeyDefaultFields { const char* key; const char* value; };

const char* lbl_8055BBA0 = "(nothing)";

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
extern int lbl_8055F19C;
extern int gSelectedControl;
// The controls screen's table: a UITable (18 rows, 2 columns) plus the controller it edits. Names unproven.
class ControlsTable : public UITable {
public:
    ControlsTable(int controller);
    ~ControlsTable(void) {}
    int controller;     // offset 0x30
    void* inputConfig;  // offset 0x34
};
struct ControlInputFields { int id, controller; u32 modifiers; u8 flag; };
extern const int lbl_80563748[2];
extern const char* lbl_8055BBA0;
int FindDriverIndex(int);
void* GetOrCreatePhysDriver(int);
void GetBindingText(char*, int, const ControlInputFields*);
extern ControlsTable* gControlsTable;
extern const char* gControllerConfigNames[];

int fn_80137C74(void);
void fn_80137C78(int);
int GetPlayerController(int);
void SetPlayerController(int, int);
void SetOptionBooleanValue(ControlValueTableHandle, const char*, int);
void SyncOptionBool(ControlValueTableHandle, const char*, u8*);
void ResetControls(int, int, int);
void FillControlsTable(ControlsTable*);
void UnhighlightControlsRow(ControlsTable*, int);
void HighlightControlsRow(ControlsTable*, int);
void UpdateControlChoiceLabel(void*);
int fn_801A902C(void*);
void BindInputByIndex(ControlInputFields*, int);

int GetControllerConfig(void);
void SetControllerConfig(int value);

void fn_8023DA2C(ControlValueTableHandle object, const char* key, int value, int write);

// Snapshot/restore controller assignments, bounded by the saved controller count.
void SaveControllerAssignments(void);
void RestoreControllerAssignments(void);
void ResetControlsToDefault(void);
int fn_8023DFB0(void);

int SelectPrevControl(void);
int SelectNextControl(void);

// The controller-type option cycler on the controls menu (vtable lbl_80341C50: the MenuWidget base virtuals plus
// these): steps through the control types fn_801A902C counts, -1 = none.
class ControlsChoiceFields : public MenuWidget {
public:
    ControlsChoiceFields(const ControlInputFields* value);
    virtual ~ControlsChoiceFields(void) {}
    virtual const char* Current(void);
    virtual void Prev(void);
    virtual void Next(void);
    int selected;
    char label[20];
};
typedef char CheckChoiceSize[sizeof(ControlsChoiceFields)==0x28?1:-1];
void fn_8023E3D8(ControlsChoiceFields* self, int direction);
void GetControlChoiceBinding(ControlsChoiceFields* self, ControlInputFields* out);
const char* GetControllerConfigName(int index);
}

extern "C" {
}

extern "C" {
}

extern "C" {

void HighlightControlsRow(ControlsTable* self, int selectedRow);
void UnhighlightControlsRow(ControlsTable* self, int selectedRow);
void UpdateControlChoiceLabel(void* pointer);


extern const ControlActionDescriptorFields gDefaultControls[17];
ControlActionInfoFields* get_control_info(const char*);
void SaveInputBinding(ControlInputFields*, const char*, ControlValueTableHandle);
typedef ControlValueTableHandle (*ControlConfigMapGetter)(void*);

class ControlsConfigCallView {public:
virtual void Slot08();
virtual void Slot0C();
virtual void Slot10();
virtual void Slot14();
virtual void Slot18();
virtual void Slot1C();
virtual void Slot20();
virtual void Slot24();
virtual void Slot28();
virtual void Slot2C();
virtual void Slot30();
virtual void Slot34();
virtual void Slot38();
virtual void Slot3C();
virtual void Slot40();
virtual void Slot44();
virtual void Slot48();
virtual void Slot4C();
virtual void Slot50();
virtual void Slot54();
virtual void Slot58();
virtual void Slot5C();
virtual void Slot60();
virtual void Slot64();
virtual void Slot68();
virtual void Slot6C();
virtual int GetMap();
};
void FillControlsTable(ControlsTable* self);


// Definitions are deliberately ordered by the original section layout.
// Zero-storage offsets are recovered; string/descriptor placement still needs
// whole-unit qualification. The choice method table remains external.
static ModuleTag controlsModuleTag;       // .sbss +0, original 8055F180
static UnkStatic123 controlsStatic123;    // .bss +0, original 804987B8
static const u32 controlsStatic7F = ARGB(0x7F, 0, 0, 0);      // .sbss +8, original 8055F188
int gSavedPlayerControllers[4];                     // .bss +0x18
int gControllerConfig;
ControlsTable* gControlsTable;
int gSelectedControl;
void* lbl_8055F198;
int lbl_8055F19C;


extern const ControlActionInfoFields all_controls[29];
extern const ControlKeyDefaultFields gDefaultControlOptions[8];
int strcasecmp(const char*, const char*);
void GamePanic(const char*, ...);
void SetOptionString(ControlValueTableHandle, const char*, const char*);
ControlActionDescriptorFields* FindDefaultControl(const char*);

// Reading a missing boolean creates it from the supplied byte default. The five
// returned bytes are intentionally unused here; materialization is the effect.
void InitDrivingOptions(void);

void ResetControls(int controller, int reset, int write);

ControlActionInfoFields* get_control_info(const char* key);
ControlActionDescriptorFields* FindDefaultControl(const char* key);



extern "C++" void operator delete(void* p);
}

extern "C" {
}

extern "C" {


void ResetPlayerPads(void);
void fn_802E8664(int);
void DebugPrint(const char*, ...);
void ResetAllControls(void);


// Same five-word records as the known menu units. Reading the shared end tag's
// fields explicitly avoids type-punning the UnkStatic123 object as a MenuItem.
// CaptionContext: game/menu.h.
// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
extern char lbl_8055B860[8];
int UIDoMappedDialog(MenuDesc*, int, int, int);
void ResetPhysicsFlagsAndState(void);
void FreePhysDrivers(void);
const char* GetControllerSocketName(int);
void SaveBinding(ControlInputFields*, const char*, ControlValueTableHandle);
void InitDriverInput(void);
int ShowControlPopup(void);

void ShowControlsMenu(int controller);

int ShowControlPopup(void);


// Original pointer-table contents recovered from DOL; not a placement claim.

extern const int lbl_80563748[2] = {20, 20};


}

int gSavedControllerCount = -1;

// Definitions ordered by original owning identities, not ordinal pairing.
extern "C" void ShowControlsMenu(int controller) {
    lbl_8055F19C = controller;
    SaveControllerAssignments();
    fn_80137C78(1);
    SetPlayerController(controller, 0);
    ResetPhysicsFlagsAndState();
    lbl_8055F198 = GetOrCreatePhysDriver(FindDriverIndex(controller));
    ControlsTable table(controller);
    gControlsTable = &table;
    MenuItem items[] = {
        MenuItem("control", 13, &table, 0, 0),
        MenuItem("input", 13, &table, 1, 0),
        MenuItem(lbl_8055B860, 6, (const void*)SelectNextControl, 0, 0x128),
        MenuItem(lbl_8055B860, 6, (const void*)SelectPrevControl, 0, 0x126),
        MenuItem(lbl_8055B860, 6, (const void*)ShowControlPopup, 0, 13),
        MenuItem(lbl_8055B860, 6, 0, -1, 27),
        MenuItem(lbl_8055B860, 6, (const void*)fn_8023DFB0, 0, 0x6F),
        MenuItem("#controller_name", GetControllerSocketName(controller)),
        MenuItem("#profile_name", IdentGetSlotName(IdentGetCurrentSlot())),
        MenuItem(controlsStatic123)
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

extern "C" void InitDrivingOptions(void) {
    for (int i = 0; i < 5; i++) {
        ControlValueTableHandle table = i < 4 ? i + 12 : 16;
        u8 autoShifting = 1, stabilityHelp = 1, brakingHelp = 0, hardcore = 0, draftMeter = 1;
        SyncOptionBool(table, "auto_shifting", &autoShifting);
        SyncOptionBool(table, "arc_stability_help", &stabilityHelp);
        SyncOptionBool(table, "arcade_braking_help", &brakingHelp);
        SyncOptionBool(table, "hardcore_mode", &hardcore);
        SyncOptionBool(table, "draft_meter", &draftMeter);
    }
}

extern "C" void ResetAllControls(void) {
    ResetPlayerPads();
    for (int controller = 0; controller < 4; controller++) {
        ResetControls(controller, 1, 0);
        switch (GetControllerConfig()) {
        case 0:
            fn_802E8664(1);
            SetOptionString(controller + 8, "horn", "POV Any");
            SetOptionString(controller + 8, "horn2", "");
            SetOptionString(controller + 8, "roll_left", "");
            SetOptionString(controller + 8, "roll_right", "");
            break;
        case 2:
            DebugPrint("MCM_NES_GRIP_DPAD_STEER is an obsolete controller configuration");
            fn_802E8664(1);
            SetOptionString(controller + 8, "steer_left", "POV Left");
            SetOptionString(controller + 8, "steer_right", "POV Right");
            SetOptionString(controller + 8, "roll_left", "Joy Left");
            SetOptionString(controller + 8, "roll_right", "Joy Right");
            SetOptionString(controller + 8, "horn", "Button 2");
            SetOptionString(controller + 8, "braking", "Button 3");
            break;
        case 3:
            DebugPrint("MCM_REMOTE_GRIP_DPD_STEER is an obsolete controller configuration");
            fn_802E8664(0);
            SetOptionString(controller + 8, "braking", "POV Back");
            SetOptionString(controller + 8, "horn", "Button 2");
            SetOptionString(controller + 8, "view", "Button 5");
            SetOptionString(controller + 8, "pitch_up", "JB Up");
            SetOptionString(controller + 8, "pitch_down", "JB Down");
            break;
        case 1:
            fn_802E8664(0);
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
void MenuDoAdvanceCareerControls(void) { DebugPrint("MenuDoAdvanceCareerControls: Shouldn't this function do something?"); }

extern "C" void fn_8023DA2C(ControlValueTableHandle object, const char* key, int value, int write) {
    u8 byteDefault = value;
    if (write) SetOptionBooleanValue(object, key, value);
    else SyncOptionBool(object, key, &byteDefault);
}

extern "C" void ResetControls(int controller, int reset, int write) {
const ControlKeyDefaultFields* value;
ControlInputFields input;
const ControlActionInfoFields* info;
ControlValueTableHandle table;
input.controller=controller;
input.flag=0;
table=controller+8;
info=all_controls;
    for (int i = 0; i < 29; i++, info++) {
        const ControlActionDescriptorFields* defaults = FindDefaultControl(info->key);
        if (defaults) {
            input.id = 0;
            if (!reset) SaveInputBinding(&input, info->key, table);
            if (input.id == 0) SetOptionString(table, info->key, defaults->defaultValue);
        } else SetOptionString(table, info->key, "");
    }
    value = gDefaultControlOptions;
    for (int i = 0; i < 8; i++, value++) SetOptionString(table, value->key, value->value);
    fn_8023DA2C(table, "force_feedback", 1, write);
}

extern "C" void SaveControllerAssignments(void) {
    gSavedControllerCount = fn_80137C74();
    int* out = gSavedPlayerControllers;
    for (int i = 0; i < gSavedControllerCount; out++, i++) *out = GetPlayerController(i);
}

extern "C" void RestoreControllerAssignments(void) {
    fn_80137C78(gSavedControllerCount);
    int* in = gSavedPlayerControllers;
    for (int i = 0; i < gSavedControllerCount; in++, i++) SetPlayerController(*in, i);
    gSavedControllerCount = -1;
}

extern "C" ControlActionInfoFields* get_control_info(const char* key) {
    const ControlActionInfoFields* info = all_controls;
    for (int i = 0; i < 29; i++, info++) {
        if (!strcasecmp(info->key, key)) return (ControlActionInfoFields*)&all_controls[i];
    }
    GamePanic("get_control_info: %s was not found in all_controls.", key);
    return 0;
}

extern "C" ControlActionDescriptorFields* FindDefaultControl(const char* key) {
    const ControlActionDescriptorFields* info = gDefaultControls;
    for (int i = 0; i < 17; i++, info++) {
        if (!strcasecmp(info->key, key)) return (ControlActionDescriptorFields*)&gDefaultControls[i];
    }
    return 0;
}

extern "C" void ResetControlsToDefault(void) {
    ResetControls(lbl_8055F19C, 1, 1);
    FillControlsTable(gControlsTable);
}

extern "C" int ShowControlPopup(void) {
    if (gSelectedControl >= 17) { ResetControlsToDefault(); return 0; }
    ControlInputFields initial;
    initial.controller = lbl_8055F19C;
    initial.flag = 0;
    ControlValueTableHandle table = ((ControlsConfigCallView*)lbl_8055F198)->GetMap();
    SaveInputBinding(&initial, gDefaultControls[gSelectedControl].key, table);
    ControlsChoiceFields choice(&initial);
    MenuItem items[] = {
        MenuItem("#title", 3, ((UITable*)gControlsTable)->Get(gSelectedControl, 0, 0), 0, 0),
        MenuItem("#input", 16, 0, (MenuArg)&choice, 0),
        MenuItem(lbl_8055B860, 6, 0, -1, 27),
        MenuItem(lbl_8055B860, 6, 0, -2, 13),
        MenuItem(controlsStatic123)
    };
    MenuDesc desc = {"controlpop.lyt", 0, 0, 0, 0};
    desc.items = items;
    if (UIDoMappedDialog(&desc, -999, -999, 1) != -1) {
        ControlInputFields selected;
        selected.controller = lbl_8055F19C;
        selected.flag = 0;
        GetControlChoiceBinding(&choice, &selected);
        table = ((ControlsConfigCallView*)lbl_8055F198)->GetMap();
        SaveBinding(&selected, gDefaultControls[gSelectedControl].key, table);
        FillControlsTable(gControlsTable);
        InitDriverInput();
    }
    return 0;
}

extern "C" int fn_8023DFB0(void) { ResetControlsToDefault(); return 0; }

extern "C" int SelectPrevControl(void) {
    UnhighlightControlsRow(gControlsTable, gSelectedControl);
    int columns = gControlsTable->used;
    gSelectedControl = (columns + gSelectedControl - 1) % columns;
    HighlightControlsRow(gControlsTable, gSelectedControl);
    return 0;
}

extern "C" int SelectNextControl(void) {
    UnhighlightControlsRow(gControlsTable, gSelectedControl);
    gSelectedControl = (gSelectedControl + 1) % gControlsTable->used;
    HighlightControlsRow(gControlsTable, gSelectedControl);
    return 0;
}

ControlsTable::ControlsTable(int controller) : UITable(18, 2, lbl_80563748) {
    this->controller = controller;
    inputConfig = GetOrCreatePhysDriver(FindDriverIndex(controller));
    FillControlsTable(this);
}

extern "C" void HighlightControlsRow(ControlsTable* self, int selectedRow) {
    if (selectedRow >= 0 && selectedRow < self->used) {
        int column = self->cols;
        while (column-- > 0) {
            const char* text = ((UITable*)self)->Get(selectedRow, column, 0);
            ((UITable*)self)->Set(selectedRow, column, text, 1);
        }
    }
}

extern "C" void UnhighlightControlsRow(ControlsTable* self, int selectedRow) {
    if (selectedRow >= 0 && selectedRow < self->used) {
        int column = self->cols;
        while (column-- > 0) {
            const char* text = ((UITable*)self)->Get(selectedRow, column, 0);
            ((UITable*)self)->Set(selectedRow, column, text, 0);
        }
    }
}

extern "C" void FillControlsTable(ControlsTable* self) {
    ((UITable*)self)->Clear();
    ControlInputFields input;
    input.controller = self->controller;
    input.flag = 0;
    const ControlActionDescriptorFields* action = gDefaultControls;
    for (int row = 0; row < 17; row++, action++) {
        const char* title = get_control_info(action->key)->displayName;
        ((UITable*)self)->Set(row, 0, title, 0);
        // The original calls the configuration object's virtual slot +0x70.
        // Its class name and the map's concrete type are deliberately unknown.
        ControlValueTableHandle map = ((ControlsConfigCallView*)self->inputConfig)->GetMap();
        SaveInputBinding(&input, action->key, map);
        char text[20];
        if (input.id == 0) {
            const char* src = lbl_8055BBA0;
            int n = 20;
            char* dst = text;
            while ((*dst++ = *src++) != 0) {
                if (--n <= 0) { dst[-1] = 0; break; }
            }
        } else GetBindingText(text, 20, &input);
        ((UITable*)self)->Set(row, 1, text, 0);
    }
    ((UITable*)self)->Set(17, 0, "Restore Defaults", 0);
}

extern "C" void UpdateControlChoiceLabel(void* pointer) {
    ControlsChoiceFields* self = (ControlsChoiceFields*)pointer;
    if (self->selected == -1) {
        const char* src = lbl_8055BBA0;
            int n = 20;
            char* dst = self->label;
        while ((*dst++ = *src++) != 0) {
            if (--n <= 0) { dst[-1] = 0; break; }
        }
    } else {
        ControlInputFields input;
        input.controller = 0;
        input.flag = 0;
        BindInputByIndex(&input, self->selected);
        GetBindingText(self->label, 20, &input);
    }
}

extern "C" void fn_8023E3D8(ControlsChoiceFields* self, int direction){int count=fn_801A902C(self)+1;int next=count+direction;++self->selected;self->selected=(self->selected+next)%count-1;UpdateControlChoiceLabel(self);}

ControlsChoiceFields::ControlsChoiceFields(const ControlInputFields* value) {
    ControlsChoiceFields* self=this;
    self->selected = -1;
    int i = fn_801A902C(self);
    while (i-- > 0) {
        ControlInputFields candidate;
        candidate.controller = 0;
        candidate.flag = 0;
        BindInputByIndex(&candidate, i);
        if (candidate.id == value->id && candidate.modifiers == value->modifiers) self->selected = i;
    }
    UpdateControlChoiceLabel(self);
}

extern "C" void GetControlChoiceBinding(ControlsChoiceFields* self, ControlInputFields* out) {
    if (self->selected == -1) { out->id = 0; return; }
    BindInputByIndex(out, self->selected);
}

extern "C" const char* GetControllerConfigName(int index) { return gControllerConfigNames[index]; }

const char* ControlsChoiceFields::Current(void) { return label; }

void ControlsChoiceFields::Next(void) { fn_8023E3D8(this, 1); }

void ControlsChoiceFields::Prev(void) { fn_8023E3D8(this, -1); }

extern "C" {
const char* gControllerConfigNames[] = {"NES Grip", "Remote Grip", "NES Grip (DPAD Steer)", "Remote Grip (DPD Steer)"};
}
