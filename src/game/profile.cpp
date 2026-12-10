// Isolated profile research: 26 owning functions; initialized-data ownership
// and full-source placement remain incomplete. Native component proofs are separate.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include <string.h>  // strlen as the intrinsic: the cursor read before it is reused after it (Key's delete loop)
#include "game/menustate.h"
#include "game/mathutil.h"
#include "game/keycode.h"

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
int RunNameEntryMenu(char*, int);
int IsCareerPathDoneInSlot(int, int);
int IsChallengePathDoneInSlot(int, int);
void UIHideGroup(int);
extern char gProfileMenuSlotNames[4][18];
extern int gProfileMenuIcons[4];
extern char* gSelectedSlotName;
void MemCardSystemLoad(void);
void MemCardSystemSave(void);
void SaveMemCard(void);
int IsMemCardPresent(void);
const char* GetLocalizedString(const char* key);
int ShowYesNoDialogWithPoll(const char* title, const char* message, int (*poll)(int*));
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

extern u8 gProfileSlotAvailable[8];
extern u8 gDemoProfileMenuShown;
extern u8 gProfileMenuTransitionInEnabled;
extern s8 gProfileMenuShownInitialized;
struct ProfileMenuShown { u8 shown; };  // names unproven
extern ProfileMenuShown gProfileMenuShown;


// The name entry screen's setup (dead in the shipped build; only its strings remain).
/* Helper names unproven */
void* LoadNameLayout(const char* name);
int LoadNameFont(const char* name);
void* FindNameWidget(void* lyt, const char* name);
void SetNameText(void* w, const char* fmt, ...);


}


inline void ProfileFontState::DrawCoordinatesNew(const void* text,f32 x,f32 y)const{DrawColoredText(text, font, x, y, color, alignment, scale, lbl_80563930, widthScale);}

extern "C" {


void ReleaseGTextFont(int);
extern "C++" void operator delete(void* p);
}


extern "C" {


extern char gProfileSelectSlotNames[4][18];
extern char gProfileSelectInfo[4][100];
void* memset(void*, int, unsigned long);
void FormatIntegerBuffer(char*, int, u32);
// Achievement result is retained as an opaque register-sized word: both this
// build's producer and consumer are four-byte stubs, so no pointee type is inferred.
static inline void ProfileCopyLabelNew(const char* src,int n,char* dst){while((*dst++=*src++)!=0){if(--n<=0){dst[-1]=0;break;}}}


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
char gProfileMenuSlotNames[4][18];
int gProfileMenuIcons[4];
char gProfileSelectSlotNames[4][18];
char gProfileSelectInfo[4][100];
char* gSelectedSlotName;
u8 gDemoProfileMenuShown;
u8 gProfileMenuTransitionInEnabled;
s8 gProfileMenuShownInitialized;
// An aggregate: small-data aggregates are 4-aligned, which leaves retail's byte gap at 0x8055F2CB (a plain unused u8
// there is dead-stripped by the linker and the flag moves down; flipdiff, G9 2026-11-17). Shape PROVISIONAL.
ProfileMenuShown gProfileMenuShown;
u8 gProfileSlotAvailable[8];


// Menu records preserve five-word physical layout; callback source types remain
// provisional. The current source is a compiling first draft, not a linked unit.
void UIPlayTransitionIn(const char*);
void UIPlayTransitionOut(const char*);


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
        if (RunNameEntryMenu(name, 18)) {
            IdentSelectSlot(slot);
            IdentClearSlot();
            IdentSetSlotName(name);
            MemCardSystemSave();
            UpdateSlotLabels();
            return 1;
        }
        return 0;
    }
    gSelectedSlotName = gProfileMenuSlotNames[slot];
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
    MenuItem items[] = {
        MenuItem(RefreshProfileSlotIcons),
        MenuItem("slot_1",gProfileMenuSlotNames[0], NoCaption()),
        MenuItem("slot_1", ValidateProfileCreation, 0),
        MenuItem("icon_1",2,&gProfileMenuIcons[0],0,0),
        MenuItem("slot_2",gProfileMenuSlotNames[1], NoCaption()),
        MenuItem("slot_2", ValidateProfileCreation, 1),
        MenuItem("icon_2",2,&gProfileMenuIcons[1],0,0),
        MenuItem("slot_3",gProfileMenuSlotNames[2], NoCaption()),
        MenuItem("slot_3", ValidateProfileCreation, 2),
        MenuItem("icon_3",2,&gProfileMenuIcons[2],0,0),
        MenuItem("slot_4",gProfileMenuSlotNames[3], NoCaption()),
        MenuItem("slot_4", ValidateProfileCreation, 3),
        MenuItem("icon_4",2,&gProfileMenuIcons[3],0,0),
        MenuItem("load",0,0,4,0),
        MenuItem("save",0,0,5,0),
        MenuItem(kKeyEscape, -1),
        sMenuEnd
    };
    MenuDesc desc={"demoprofile.lyt",0,0,0,0};
    desc.items=items;
    UpdateSlotLabels();
    if (!gProfileMenuShownInitialized) {
        gProfileMenuShown.shown=1;
        gProfileMenuShownInitialized=1;
    }
    int done=0;
    int result=-1;
    while (!done) {
        if (gProfileMenuShown.shown && gProfileMenuTransitionInEnabled) UIPlayTransitionIn(desc.layout);
        result=UIDoMappedDialog(&desc,-999,-999,1);
        if (result==-1) {
            gProfileMenuShown.shown=1;
            UIPlayTransitionOut(desc.layout);
        } else gProfileMenuShown.shown=0;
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
    for (int slot = 0; slot < 4; slot++) {
        char* name = gProfileSelectSlotNames[slot];
        char* description = gProfileSelectInfo[slot];
        if (IdentIsSlotEmpty(slot)) {
            const char* src = GetLocalizedString("PlayerName:EMPTY");
            ProfileCopyLabelNew(src,18,name);
            memset(description, 0, 100);
            gProfileSlotAvailable[slot] = emptyAvailable;
        } else {
            char key[100];
            SafeSprintf(key, 100, "PlayerName:%d", slot + 1);
            const char* src = GetLocalizedString(key);
            ProfileCopyLabelNew(src,18,name);
            FormatIntegerBuffer(description, 100, AchievementsGetForSlot(0, slot));
            gProfileSlotAvailable[slot] = 1;
        }
    }
}

void InitProfileSlotMenu(void) {
    u8* available = gProfileSlotAvailable;
    for (int i = 0; i < 4; i++, available++) {
        if (!*available) {
            UIDisableGroup(i + 1);
        }
    }
    UISetMenuIndex(IdentGetCurrentSlot());
}

int ShowProfileSelectionMenu(int* slot, int (*confirm)(int), int create) {
    MenuItem items[] = {
        MenuItem(InitProfileSlotMenu),
        MenuItem("slot_1",gProfileSelectSlotNames[0], NoCaption()),
        MenuItem("info_1",gProfileSelectInfo[0], NoCaption()),
        MenuItem("slot_1", confirm, 0),
        MenuItem("slot_2",gProfileSelectSlotNames[1], NoCaption()),
        MenuItem("info_2",gProfileSelectInfo[1], NoCaption()),
        MenuItem("slot_2", confirm, 1),
        MenuItem("slot_3",gProfileSelectSlotNames[2], NoCaption()),
        MenuItem("info_3",gProfileSelectInfo[2], NoCaption()),
        MenuItem("slot_3", confirm, 2),
        MenuItem("slot_4",gProfileSelectSlotNames[3], NoCaption()),
        MenuItem("info_4",gProfileSelectInfo[3], NoCaption()),
        MenuItem("slot_4", confirm, 3),
        MenuItem("load",0,0,4,0),
        MenuItem("save",0,0,5,0),
        MenuItem(kKeyEscape, -1),
        sMenuEnd
    };
    MenuDesc desc={"demoprofile.lyt",0,0,0,0};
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

int RunDemoProfileMenu(void) {
    gDemoProfileMenuShown = 1;
    return DisplayProfileMenu();
}

void InitializeProfileSlot(void) {
    int slot;
    if (SelectProfileToOverwrite(&slot)) {
        IdentSelectSlot(slot);
        IdentClearSlot();
        IdentSetSlotName(IdentGetDefaultName(slot));
        if (IsMemCardPresent()) {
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
    int fontHeight = GetGTextFontHeight(font.font);
    font.scale = (f32)h / (f32)fontHeight;
}

int ProfileTextState::Key(int key) {
    switch (key) {
    case 0x6F: {
        int length = strlen(text);
        int next = cursor + 1;
        if(length < next) next=length; cursor=next;
        active = 1;
        break;
    }
    case 0x20: {
        active = 1;
        int next = cursor - 1;
        cursor = next < 0 ? 0 : next;
        break;
    }
    default: return 0;
    }
    return 1;
}

void ProfileTextState::Draw(void) {
    f32 x, y;
    CalculateScreenPosition(&x, &y, this->x, this->y);
    if (active) font.color = 0xFFFFFFFF;
    else {
        font.color = 0xFF000000;
        int height = h;
        f32 width = CalculateTextWidth(font.font, text, font.widthScale);
        width=font.scale*width;DrawColoredQuad(0xFFFFFFFF, x, y, x+width, y - (f32)height, 0.0f);
    }
    // Use the observed font payload through a typed inline call.
    // The original method name and inline boundary remain unknown.
    f32 callY=y;f32 callX=x;font.DrawCoordinatesNew(displayed,callX,callY);
    // Original prefix starts at sp+0x10; capacity 18 is inferred from slot names,
    // not independently recoverable from the non-bounds-checked sprintf call.
    char prefix[18];
    sprintf(prefix, "%*.*s", cursor, cursor, text);
    f32 width = CalculateTextWidth(font.font, prefix, font.widthScale) * font.scale;
    f32 cursorX = x + width;
    DrawColoredQuad(0xFFFFD03F, cursorX - lbl_80563930, y, lbl_80563930 + cursorX,
               y - (f32)h, 0.0f);
}

void ProfileKeyboardState::Enter(void) {
    f32 cellWidth;f32 width=(f32)w;f32 cellHeight=(f32)h/4.0f;cellWidth=width/10.0f;
    f32 textWidth = CalculateTextWidth(font.font, "BS", font.widthScale);
    textWidth=font.scale*textWidth;f32 fitWidth=(cellWidth-5.5f)/textWidth;
    int fontHeight=GetGTextFontHeight(font.font);f32 heightGap=cellHeight-5.5f;f32 fitHeight=heightGap/(f32)fontHeight;
    font.scale = fitHeight < fitWidth ? fitHeight : fitWidth;
    upper=0;upper=!upper;
    const char* key = upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER";
const char* src;int n;char* dst;src=GetLocalizedString(key);dst=shiftLabel;n=10;
    while ((*dst++ = *src++) != 0) {
        if (--n <= 0) { dst[-1] = 0; break; }
    }
}

inline int ProfileKeyboardState::Key(int key) {
    switch (key) {
    case kKeyPause: {
        upper=!upper;
        const char* src=GetLocalizedString(upper ? "UIKeyboard:SHIFT_UPPER" : "UIKeyboard:SHIFT_LOWER");
        int n=10;
        char* dst=shiftLabel;
        while ((*dst++=*src++)!=0) {
            if (--n<=0) {dst[-1]=0;break;}
        }
        break;
    }
    case kKeyUp: this->row=(this->row+3)%4; break;
    case kKeyDown: this->row=(this->row+1)%4; break;
    case kKeyLeft: this->column=(this->column+9)%10; break;
    case kKeyRight: this->column=(this->column+1)%10; break;
    case kKeyEnter: {
        // row is declared before column: retail colours the column read after the row read (native colour fit).
        int row;
        int column=this->column;
        if (column==9 && this->row==3) return 0;
        if (column==8 && this->row==3) {
            int i=textItem.cursor;
            if (i==0) break;
            int length=strlen(textItem.text);
            if (length==0) break;
            for (;i<=length;i++) textItem.text[i-1]=textItem.text[i];
            textItem.cursor=textItem.cursor-1;
            textItem.text[length-1]=0;
            textItem.active=1;
        } else {
            row=this->row;
            const char* keys=upper ? "!@#$%^&*()ABCDEFGHIJKLMNOPQRSTUVWXYZ. " : "1234567890abcdefghijklmnopqrstuvwxyz. ";
            char ch=keys[row*10+column];
            if (!textItem.active) {
                memset(textItem.text,0,17);
                textItem.cursor=0;
            }
            int length=strlen(textItem.text);
            if (length==16) break;
            for (int i=length;i>textItem.cursor;i--) textItem.text[i]=textItem.text[i-1];
            textItem.text[textItem.cursor]=ch;
            textItem.active=1;
            textItem.cursor=textItem.cursor+1;
        }
        break;
    }
    default: return 0;
    }
    return 1;
}

inline void ProfileKeyboardState::Draw(void) {
    f32 x, y;
    CalculateScreenPosition(&x, &y, this->x, this->y);
    f32 cellHeight;
    f32 cellWidth = (f32)w / 10.0f;
    cellHeight = Mul((f32)h, 0.25f);
    f32 border;
    f32 left;
    f32 top;
    left = x + cellWidth * (f32)this->column;
    top = y - cellHeight * (f32)this->row;
    // right/bottom are unused: the target still converts column+1 and row+1 (xoris/stw) but drops the float math.
    f32 right = x + cellWidth * (f32)(this->column + 1);
    f32 bottom = y - cellHeight * (f32)(this->row + 1);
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
            if (row == 3 && column == 9) DrawTextFormatted(&font, x, y, "%cOK", 1);
            else if (row == 3 && column == 8) DrawTextFormatted(&font, x, y, "%cBS", 1);
            else {
                const char* keys = upper ? "!@#$%^&*()ABCDEFGHIJKLMNOPQRSTUVWXYZ. " : "1234567890abcdefghijklmnopqrstuvwxyz. ";
                DrawTextFormatted(&font, x, y, "%c%c", 1, keys[row * 10 + column]);
            }
            x = x + cellWidth;
        }
        y = y - cellHeight;
    }
}
