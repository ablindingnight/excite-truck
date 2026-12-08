// Isolated profile research: 26 owning functions; initialized-data ownership
// and full-source placement remain incomplete. Native component proofs are separate.
#include "game/common.h"
#include <string.h>  // strlen as the intrinsic: the cursor read before it is reused after it (Key's delete loop)
#include "game/menustate.h"
#include "game/captionctx.h"
#include "game/mathutil.h"

// Retail's first .sdata2 entry (name unproven). A whole number, so MWCC keeps the load.
const f32 lbl_80563930 = 1;


extern "C" void ReleaseGTextFont(int);
// Physical font payload and release sequence are observed at +0x34/+0x78.
// No held base-method implementation is reconstructed by these declarations.
class ProfileFontState {
public:
    ~ProfileFontState(void) { ReleaseGTextFont(font); font=0; }
    int font; u32 color; int alignment; f32 scale,widthScale;inline void DrawCoordinatesNew(const void* text,f32 x,f32 y)const;
};
// Both states are file-local (unnamed namespace): retail's Key reaches its keyboard rows from the .data section base
// (ordinary pooled literals, not weak @STRING@ objects), and those rows sit after the vtables, i.e. Key is compiled in
// the deferred phase (an inline method reached only through the vtable). Names unproven.
namespace {
class ProfileTextState : public MenuState {
public:
    virtual ~ProfileTextState(void) {}
    virtual void Enter(void);
    virtual void Draw(void);
    virtual int Key(int key);
    u8 displayed[20]; // Physical span; original field semantics remain unknown.
    char* text; int cursor;
    ProfileFontState font;
    bool active;
};
class ProfileKeyboardState : public MenuState {
public:
    virtual ~ProfileKeyboardState(void);
    virtual void Enter(void);
    virtual int Key(int key);   // declared before Draw: the deferred batch emits members in declaration order
    virtual void Draw(void);
    ProfileTextState textItem;
    int column,row;
    bool upper; char shiftLabel[10];
    ProfileFontState font;
};
}
typedef char CheckProfileFontSize[sizeof(ProfileFontState)==0x14?1:-1];
typedef char CheckProfileTextSize[sizeof(ProfileTextState)==0x4C?1:-1];
typedef char CheckProfileKeyboardSize[sizeof(ProfileKeyboardState)==0x8C?1:-1];


int IdentIsSlotEmpty(int slot);
int IdentGetCurrentSlot(void);
const char* IdentGetSlotName(int);
int IdentIsSlotUsed(int);
void IdentSelectSlot(int slot);
void IdentClearSlot(void);
const char* IdentGetDefaultName(int slot);
void IdentSetSlotName(const char* name);

u32 AchievementsGetForSlot(int, int);

extern "C" {
void fn_802E712C(void);
int SafeSprintf(char*, unsigned long, const char*, ...);
int InitializeNameEntryMenu(char*, int);
int IsCareerPathDoneInSlot(int, int);
int IsChallengePathDoneInSlot(int, int);
void UIHideGroup(int);
extern char gProfileMenuSlotNames[4][18];
extern int gProfileMenuIcons[4];
extern char* lbl_8055F2C4;
void MemCardSystemLoad(void);
void MemCardSystemSave(void);
void SaveMemCard(void);
int fn_802E8D84(void);
const char* GetLocalizedString(const char* key);
int ShowYesNoDialogWithPoll(const char* title, const char* message, int flags);
void UIDisableGroup(int item);
void UISetMenuIndex(int item);
int GetGTextFontHeight(int font);
void CalculateScreenPosition(f32*, f32*, int, int);
void DrawColoredQuad(u32, f32, f32, f32, f32, f32);
void DrawColoredText(const void*, int, f32, f32, u32, int, f32, f32, f32);
int sprintf(char*, const char*, ...);
f32 CalculateTextWidth(int font, const char* text, f32 widthScale);

// Forward declarations for bodies defined below.
void UpdateSlotLabels(void);
int DisplayProfileMenu(void);
int ShowProfileSelectionMenu(int* slot, int (*confirm)(int), int create);

extern u8 lbl_8055F2D0[8];
extern u8 lbl_8055F2C8;
extern u8 lbl_8055F2C9;
extern s8 lbl_8055F2CA;
struct ProfileMenuShown { u8 shown; };  // names unproven
extern ProfileMenuShown lbl_8055F2CC;




// The name entry screen's setup (dead in the shipped build; only its strings remain).
/* Helper names unproven */
void* LoadNameLayout(const char* name);
int LoadNameFont(const char* name);
void* FindNameWidget(void* lyt, const char* name);
void SetNameText(void* w, const char* fmt, ...);









struct ProfileTextFields {
    u8 pad0[0x10];
    s32 height;        // +0x10, direct lwz at 8024D004
    u8 pad14[0x20];
    s32 font;          // +0x34, direct lwz at 8024CFFC
    u8 pad38[8];
    f32 scale;         // +0x40, direct stfs at 8024D03C
};

}

extern "C" {




// Only observed fields are named; this does not assert a recovered class hierarchy.
struct ProfileCursorFields {
    u8 pad0[0x2C];
    char* text;
    int cursor;
    u8 pad34[0x14];
    u8 dirty;
};
}

extern "C" {


struct ProfileKeyboardFitFields {
    u8 pad0[0xC];
    int width;                    // +0x0C
    int height;                   // +0x10
    u8 pad14[0x58];
    bool upper;                     // +0x6C
    char shiftLabel[10];          // +0x6D
    u8 pad77;
    int font;                     // +0x78
    u8 pad7C[8];
    f32 scale;                    // +0x84
    f32 widthScale;               // +0x88
};
}

extern "C" {


struct ProfileTextDrawFields {
    u8 pad0[4];
    int x, y, width, height;       // +0x04..+0x10
    u8 pad14[4];
    u8 stringObject[0x14];         // +0x18, opaque; draw takes object address
    char* text;                   // +0x2C
    int cursor;                   // +0x30
    int font;                     // +0x34
    u32 color;                    // +0x38
    int alignment;                // +0x3C
    f32 scale, widthScale;        // +0x40,+0x44
    u8 active;                    // +0x48
};
}

inline void ProfileFontState::DrawCoordinatesNew(const void* text,f32 x,f32 y)const{DrawColoredText(text, font, x, y, color, alignment, scale, lbl_80563930, widthScale);}

extern "C" {


// Physical cleanup views only. The original retains null checks for embedded
// member addresses; these are represented explicitly, not claimed idiomatic C++.
void ReleaseGTextFont(int);
extern "C++" void operator delete(void* p);
struct ProfileTextCleanupFields { u8 pad0[0x34]; int font; };
struct ProfileKeyboardCleanupFields {
    u8 pad0[0x18];
    ProfileTextCleanupFields text;
    u8 pad50[0x28];
    int font;
};
}

extern "C" {
}



extern "C" {


extern char gProfileSelectSlotNames[4][18];
extern char gProfileSelectInfo[4][100];
void* memset(void*, int, unsigned long);
void FormatIntegerBuffer(char*, int, u32);
// Achievement result is retained as an opaque register-sized word: both this
// build's producer and consumer are four-byte stubs, so no pointee type is inferred.
static inline void ProfileCopyLabelNew(const char* src,int n,char* dst){while((*dst++=*src++)!=0){if(--n<=0){dst[-1]=0;break;}}}


struct ProfileKeyboardDrawFields {
    u8 pad0[4]; int x, y, width, height;
    u8 pad14[0x50];
    int selectedColumn, selectedRow; // +0x64,+0x68
    bool upper; char shiftLabel[10]; u8 pad77;
    int font; u32 color; int alignment; f32 scale, widthScale;
};
extern const char lbl_80344120[40];
extern const char lbl_80344148[40];
// The callee's va_list starts after two GPR and two FP fixed arguments.
// Its first two FP values are drawing coordinates, not format substitutions.
#ifdef __MWERKS__
void DrawTextFormatted(const void*, f32, f32, const char*, ...);
#else
// PORT: gtext's definition takes (st, fmt, x, y, ...): reorder for the x86 stack (PPC floats ride in FPRs).
void DrawTextFormatted(const void*, const char*, f32, f32, ...);
#define DrawTextFormatted(st, x, y, fmt, ...) (DrawTextFormatted)(st, fmt, x, y, ##__VA_ARGS__)
#endif
}

extern "C" {


// Original BSS is exactly the following physical spans, without dummy data.
static ModuleTag profileModuleTag;
static UnkStatic123 profileStatic123;
static const u32 profileStatic7F = ARGB(0x7F, 0, 0, 0);
char gProfileMenuSlotNames[4][18];
int gProfileMenuIcons[4];
char gProfileSelectSlotNames[4][18];
char gProfileSelectInfo[4][100];
char* lbl_8055F2C4;
u8 lbl_8055F2C8;
u8 lbl_8055F2C9;
s8 lbl_8055F2CA;
// An aggregate: small-data aggregates are 4-aligned, which leaves retail's byte gap at 0x8055F2CB (a plain unused u8
// there is dead-stripped by the linker and the flag moves down; flipdiff, G9 2026-11-17). Shape PROVISIONAL.
ProfileMenuShown lbl_8055F2CC;
u8 lbl_8055F2D0[8];


// Menu records preserve five-word physical layout; callback source types remain
// provisional. The current source is a compiling first draft, not a linked unit.
struct ProfileMenuItem {
    ProfileMenuItem(const char* n, int t, const void* d, int a0, int a1) {
        type=t; name=n; data=d; arg0=a0; arg1=a1;
    }
    // A text item with the default caption context, read through its address first (as menu.h's text item).
    ProfileMenuItem(const char* n, const char* t, const CaptionContext& context = CaptionContext()) {
        CaptionContext c(*reinterpret_cast<const int*>(&context));
        type=3; name=n; data=t; arg0=c.value; arg1=0;
    }
    ProfileMenuItem(const UnkStatic123& end) {
        name=(const char*)end.unk0; type=end.unk4; data=(const void*)end.unk8;
        arg0=end.unkC; arg1=end.unk10;
    }
    const char* name; int type; const void* data; int arg0,arg1;
};
struct ProfileMenuDesc {
    const char* layout; ProfileMenuItem* items;
    int (*poll)(int*); int unkC,unk10;
};
extern char lbl_8055BAC0[8];
extern char lbl_8055B860[8];
int UIDoMappedDialog(ProfileMenuDesc*, int, int, int);
void UIPlayTransitionIn(const char*);
void UIPlayTransitionOut(const char*);



struct ProfileKeyboardInputFields {
    u8 pad0[0x44]; char* text; int cursor;
    u8 pad4C[0x14]; u8 dirty; u8 pad61[3];
    int selectedColumn,selectedRow;
    bool upper; char shiftLabel[10]; u8 pad77;
};
}

extern "C" {

}

// Definitions in address order.
extern "C" {
void fn_8024C370(void) {}

}

ProfileKeyboardState::~ProfileKeyboardState(void) {}

// Unused (stripped by the linker); defined here, after the destructor, because retail's weak ~ProfileTextState follows
// ~ProfileKeyboardState and its strings open .data. It constructs a keyboard state: retail's .data keeps a zero-filled
// MenuState table copy (FACTS 2026-11-17 08:29/13:25), which the unit emits only when it builds a MenuState.
// NOTE (legitimate source: invented name and body, linker-stripped in retail; AIDS_VERDICTS row).
static void SetupNameEntry(int upper, const char* name, int len) {
    void* lyt = LoadNameLayout("profile_name.lyt");
    int font = LoadNameFont("uifnt.gtx");
    const char* shift = upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER";
    SetNameText(FindNameWidget(lyt, "name_field"), name, len);
    SetNameText(FindNameWidget(lyt, "name_widget"), shift, font);
    new ProfileKeyboardState;
}

extern "C" {
// Slot label and selection-icon refresh, 8024C464-8024C524.
void UpdateSlotLabels(void) {
    char* name = &gProfileMenuSlotNames[0][0];
    int* icon = gProfileMenuIcons;
    for (int slot = 0; slot < 4; slot++, name += 18, icon++) {
        SafeSprintf(name, 18, "%s", IdentGetSlotName(slot));
        if (!IdentIsSlotEmpty(slot) && slot == IdentGetCurrentSlot()) {
            if (IdentIsSlotUsed(slot)) *icon = 2;
            else *icon = 1;
        } else *icon = 0;
    }
}

int LoadProfileData(void) {
    fn_802E712C();
    MemCardSystemLoad();
    UpdateSlotLabels();
    return 0;
}

int SaveAndUpdateSlotLabels(void) {
    MemCardSystemSave();
    UpdateSlotLabels();
    return 0;
}

int SelectOrCreateProfileSlot(int slot) {
    if (IdentIsSlotEmpty(slot)) {
        char name[18] = {0};
        if (InitializeNameEntryMenu(name, 18)) {
            IdentSelectSlot(slot);
            IdentClearSlot();
            IdentSetSlotName(name);
            MemCardSystemSave();
            UpdateSlotLabels();
            return 1;
        }
        return 0;
    }
    lbl_8055F2C4 = gProfileMenuSlotNames[slot];
    IdentSelectSlot(slot);
    UpdateSlotLabels();
    return 1;
}

void RefreshProfileSlotIcons(void) {
    int current = IdentGetCurrentSlot();
    
    for (int slot = 0; slot < 4; slot++) {
        unsigned int valid=1;
        for (int j = 0; j < 3; j++) if (!IsCareerPathDoneInSlot(j, slot)) valid = 0;
        for (int j = 0; j < 2; j++) if (!IsChallengePathDoneInSlot(j, slot)) valid = 0;
        if (valid) UIHideGroup(slot + 1);
        else UIHideGroup(slot + 11);
        if (slot == current) UISetMenuIndex((slot << 1) + valid);
    }
}


int ValidateProfileCreation(int slot) {
    int allowed = 0;
    if (!IdentIsSlotEmpty(slot) || ShowYesNoDialogWithPoll(GetLocalizedString("Profile:TITLE"), GetLocalizedString("Profile:CONFIRM_CREATE"), 0)) {
        allowed = 1;
    }
    return allowed;
}

int DisplayProfileMenu(void) {
    ProfileMenuItem items[] = {
        ProfileMenuItem(lbl_8055BAC0,8,(const void*)RefreshProfileSlotIcons,0,0),
        ProfileMenuItem("slot_1",gProfileMenuSlotNames[0]),
        ProfileMenuItem("slot_1",0,(const void*)ValidateProfileCreation,0,0),
        ProfileMenuItem("icon_1",2,&gProfileMenuIcons[0],0,0),
        ProfileMenuItem("slot_2",gProfileMenuSlotNames[1]),
        ProfileMenuItem("slot_2",0,(const void*)ValidateProfileCreation,1,0),
        ProfileMenuItem("icon_2",2,&gProfileMenuIcons[1],0,0),
        ProfileMenuItem("slot_3",gProfileMenuSlotNames[2]),
        ProfileMenuItem("slot_3",0,(const void*)ValidateProfileCreation,2,0),
        ProfileMenuItem("icon_3",2,&gProfileMenuIcons[2],0,0),
        ProfileMenuItem("slot_4",gProfileMenuSlotNames[3]),
        ProfileMenuItem("slot_4",0,(const void*)ValidateProfileCreation,3,0),
        ProfileMenuItem("icon_4",2,&gProfileMenuIcons[3],0,0),
        ProfileMenuItem("load",0,0,4,0),
        ProfileMenuItem("save",0,0,5,0),
        ProfileMenuItem(lbl_8055B860,6,0,-1,27),
        ProfileMenuItem(profileStatic123)
    };
    ProfileMenuDesc desc={"demoprofile.lyt",0,0,0,0};
    desc.items=items;
    UpdateSlotLabels();
    if (!lbl_8055F2CA) {
        lbl_8055F2CC.shown=1;
        lbl_8055F2CA=1;
    }
    int done=0;
    int result=-1;
    while (!done) {
        if (lbl_8055F2CC.shown && lbl_8055F2C9) UIPlayTransitionIn(desc.layout);
        result=UIDoMappedDialog(&desc,-999,-999,1);
        if (result==-1) {
            lbl_8055F2CC.shown=1;
            UIPlayTransitionOut(desc.layout);
        } else lbl_8055F2CC.shown=0;
        switch(result) {
        case -1: done=1; break;
        case 4: LoadProfileData(); break;
        case 5: SaveAndUpdateSlotLabels(); break;
        default: done=SelectOrCreateProfileSlot(result); break;
        }
    }
    return result!=-1;
}

void InitializePlayerProfiles(int emptyAvailable) {
    char* name = &gProfileSelectSlotNames[0][0];
    char* description = &gProfileSelectInfo[0][0];
    u8* available;int slot=0;available=lbl_8055F2D0;
    for (; slot < 4; slot++, name += 18, description += 100, available++) {
        if (IdentIsSlotEmpty(slot)) {
            const char* src = GetLocalizedString("PlayerName:EMPTY");
            ProfileCopyLabelNew(src,18,name);
            memset(description, 0, 100);
            *available = emptyAvailable;
        } else {
            char key[100];
            SafeSprintf(key, 100, "PlayerName:%d", slot + 1);
            const char* src = GetLocalizedString(key);
            ProfileCopyLabelNew(src,18,name);
            FormatIntegerBuffer(description, 100, AchievementsGetForSlot(0, slot));
            *available = 1;
        }
    }
}

void InitProfileSlotMenu(void) {
    u8* available = lbl_8055F2D0;
    for (int i = 0; i < 4; i++, available++) {
        if (!*available) {
            UIDisableGroup(i + 1);
        }
    }
    UISetMenuIndex(IdentGetCurrentSlot());
}

int ShowProfileSelectionMenu(int* slot, int (*confirm)(int), int create) {
    ProfileMenuItem items[] = {
        ProfileMenuItem(lbl_8055BAC0,8,(const void*)InitProfileSlotMenu,0,0),
        ProfileMenuItem("slot_1",gProfileSelectSlotNames[0]),
        ProfileMenuItem("info_1",gProfileSelectInfo[0]),
        ProfileMenuItem("slot_1",0,(const void*)confirm,0,0),
        ProfileMenuItem("slot_2",gProfileSelectSlotNames[1]),
        ProfileMenuItem("info_2",gProfileSelectInfo[1]),
        ProfileMenuItem("slot_2",0,(const void*)confirm,1,0),
        ProfileMenuItem("slot_3",gProfileSelectSlotNames[2]),
        ProfileMenuItem("info_3",gProfileSelectInfo[2]),
        ProfileMenuItem("slot_3",0,(const void*)confirm,2,0),
        ProfileMenuItem("slot_4",gProfileSelectSlotNames[3]),
        ProfileMenuItem("info_4",gProfileSelectInfo[3]),
        ProfileMenuItem("slot_4",0,(const void*)confirm,3,0),
        ProfileMenuItem("load",0,0,4,0),
        ProfileMenuItem("save",0,0,5,0),
        ProfileMenuItem(lbl_8055B860,6,0,-1,27),
        ProfileMenuItem(profileStatic123)
    };
    ProfileMenuDesc desc={"demoprofile.lyt",0,0,0,0};
    desc.items=items;
    InitializePlayerProfiles(create);
    int result=UIDoMappedDialog(&desc,-999,-999,1);
    if (result==-1) return 0;
    if (slot) *slot=result;
    return 1;
}

int ValidateProfileOverwrite(int slot){
if(IdentIsSlotEmpty(slot))return 1;
const char* message="Do you really want overwrite this profile?";
const char* title="Create Profile";
return ShowYesNoDialogWithPoll(title,message,0);
}

int SelectProfileToOverwrite(int* slot) { return ShowProfileSelectionMenu(slot, ValidateProfileOverwrite, 1); }
int SelectProfileToLoad(int* slot) { return ShowProfileSelectionMenu(slot, 0, 0); }

int fn_8024CF54(void) {
    lbl_8055F2C8 = 1;
    return DisplayProfileMenu();
}

void InitializeProfileSlot(void) {
    int slot;
    if (SelectProfileToOverwrite(&slot)) {
        IdentSelectSlot(slot);
        IdentClearSlot();
        IdentSetSlotName(IdentGetDefaultName(slot));
        if (fn_802E8D84()) {
            SaveMemCard();
        }
    }
}

void SelectAndLoadProfile(void) {
    int slot;
    if (SelectProfileToLoad(&slot)) {
        IdentSelectSlot(slot);
    }
}

}

void ProfileTextState::Enter(void) {
    ProfileTextFields* self=(ProfileTextFields*)this;
    int fontHeight = GetGTextFontHeight(self->font);
    self->scale = (f32)self->height / (f32)fontHeight;
}

int ProfileTextState::Key(int key) {
    ProfileCursorFields* self=(ProfileCursorFields*)this;
    switch (key) {
    case 0x6F: {
        int length = strlen(self->text);
        int next = self->cursor + 1;
        if(length < next) next=length; self->cursor=next;
        self->dirty = 1;
        break;
    }
    case 0x20: {
        self->dirty = 1;
        int next = self->cursor - 1;
        self->cursor = next < 0 ? 0 : next;
        break;
    }
    default: return 0;
    }
    return 1;
}

void ProfileTextState::Draw(void) {
    ProfileTextDrawFields* self=(ProfileTextDrawFields*)this;
    f32 x, y;
    CalculateScreenPosition(&x, &y, self->x, self->y);
    if (self->active) self->color = 0xFFFFFFFF;
    else {
        self->color = 0xFF000000;
        int height = self->height;
        f32 width = CalculateTextWidth(self->font, self->text, self->widthScale);
        width=self->scale*width;DrawColoredQuad(0xFFFFFFFF, x, y, x+width, y - (f32)height, 0.0f);
    }
    // Use the observed font payload through a typed inline call.
    // The original method name and inline boundary remain unknown.
    f32 callY=y;f32 callX=x;this->font.DrawCoordinatesNew(self->stringObject,callX,callY);
    // Original prefix starts at sp+0x10; capacity 18 is inferred from slot names,
    // not independently recoverable from the non-bounds-checked sprintf call.
    char prefix[18];
    sprintf(prefix, "%*.*s", self->cursor, self->cursor, self->text);
    f32 width = CalculateTextWidth(self->font, prefix, self->widthScale) * self->scale;
    f32 cursorX = x + width;
    DrawColoredQuad(0xFFFFD03F, cursorX - lbl_80563930, y, lbl_80563930 + cursorX,
               y - (f32)self->height, 0.0f);
}

void ProfileKeyboardState::Enter(void) {
    ProfileKeyboardFitFields* self=(ProfileKeyboardFitFields*)this;
    f32 cellWidth;f32 width=(f32)self->width;f32 cellHeight=(f32)self->height/4.0f;cellWidth=width/10.0f;
    f32 textWidth = CalculateTextWidth(self->font, "BS", self->widthScale);
    textWidth=self->scale*textWidth;f32 fitWidth=(cellWidth-5.5f)/textWidth;
    int fontHeight=GetGTextFontHeight(self->font);f32 heightGap=cellHeight-5.5f;f32 fitHeight=heightGap/(f32)fontHeight;
    self->scale = fitHeight < fitWidth ? fitHeight : fitWidth;
    self->upper=0;self->upper=!self->upper;
    const char* key = self->upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER";
const char* src;int n;char* dst;src=GetLocalizedString(key);dst=self->shiftLabel;n=10;
    while ((*dst++ = *src++) != 0) {
        if (--n <= 0) { dst[-1] = 0; break; }
    }
}

inline int ProfileKeyboardState::Key(int key) {
    ProfileKeyboardInputFields* self=(ProfileKeyboardInputFields*)this;
    switch (key) {
    case 0x113: {
        self->upper=!self->upper;
        const char* src=GetLocalizedString(self->upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER");
        int n=10;
        char* dst=self->shiftLabel;
        while ((*dst++=*src++)!=0) {
            if (--n<=0) {dst[-1]=0;break;}
        }
        break;
    }
    case 0x126: self->selectedRow=(self->selectedRow+3)%4; break;
    case 0x128: self->selectedRow=(self->selectedRow+1)%4; break;
    case 0x125: self->selectedColumn=(self->selectedColumn+9)%10; break;
    case 0x127: self->selectedColumn=(self->selectedColumn+1)%10; break;
    case 13: {
        // row is declared before column: retail colours the column read after the row read (native colour fit).
        int row;
        int column=self->selectedColumn;
        if (column==9 && self->selectedRow==3) return 0;
        if (column==8 && self->selectedRow==3) {
            int i=self->cursor;
            if (i==0) break;
            int length=strlen(self->text);
            if (length==0) break;
            for (;i<=length;i++) self->text[i-1]=self->text[i];
            self->cursor=self->cursor-1;
            self->text[length-1]=0;
            self->dirty=1;
        } else {
            row=self->selectedRow;
            const char* keys=self->upper ? "!@#$%^&*()ABCDEFGHIJKLMNOPQRSTUVWXYZ. " : "1234567890abcdefghijklmnopqrstuvwxyz. ";
            char ch=keys[row*10+column];
            if (!self->dirty) {
                memset(self->text,0,17);
                self->cursor=0;
            }
            int length=strlen(self->text);
            if (length==16) break;
            for (int i=length;i>self->cursor;i--) self->text[i]=self->text[i-1];
            self->text[self->cursor]=ch;
            self->dirty=1;
            self->cursor=self->cursor+1;
        }
        break;
    }
    default: return 0;
    }
    return 1;
}

inline void ProfileKeyboardState::Draw(void) {
    ProfileKeyboardDrawFields* self=(ProfileKeyboardDrawFields*)this;
    f32 x, y;
    CalculateScreenPosition(&x, &y, self->x, self->y);
    f32 cellHeight;
    f32 cellWidth = (f32)self->width / 10.0f;
    cellHeight = Mul((f32)self->height, 0.25f);
    f32 border;
    f32 left;
    f32 top;
    left = x + cellWidth * (f32)self->selectedColumn;
    top = y - cellHeight * (f32)self->selectedRow;
    // right/bottom are unused: the target still converts column+1 and row+1 (xoris/stw) but drops the float math.
    f32 right = x + cellWidth * (f32)(self->selectedColumn + 1);
    f32 bottom = y - cellHeight * (f32)(self->selectedRow + 1);
    border = 4.0f;
    DrawColoredQuad(0xFFAF7F00, left, top, left + cellWidth, top - border, 0.0f);
    DrawColoredQuad(0xFFAF7F00, left, top - cellHeight, left + cellWidth, border + (top - cellHeight), 0.0f);
    DrawColoredQuad(0xFFAF7F00, left, top, left + border, top - cellHeight, 0.0f);
    DrawColoredQuad(0xFFAF7F00, left + cellWidth, top, (left + cellWidth) - border, top - cellHeight, 0.0f);
    f32 half = 0.5f;
    y = y - cellHeight * half;
    f32 startX = x + cellWidth * half;
    for (int row = 0; row < 4; row++) {
        x = startX;
        for (int column = 0; column < 10; column++) {
            if (row == 3 && column == 9) DrawTextFormatted(&self->font, x, y, "%cOK", 1);
            else if (row == 3 && column == 8) DrawTextFormatted(&self->font, x, y, "%cBS", 1);
            else {
                const char* keys = self->upper ? "!@#$%^&*()ABCDEFGHIJKLMNOPQRSTUVWXYZ. " : "1234567890abcdefghijklmnopqrstuvwxyz. ";
                DrawTextFormatted(&self->font, x, y, "%c%c", 1, keys[row * 10 + column]);
            }
            x = x + cellWidth;
        }
        y = y - cellHeight;
    }
}
