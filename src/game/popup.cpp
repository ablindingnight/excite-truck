// Tutorial popups (0x801DE7E8-0x801DF6FC): the one-time hint screens ("Nice Landing!", morphs, excite
// turbo/jump/overheat...) read from popups.val, remembered per save slot in "popups_seen", shown with a
// box, text and "Press A to continue" (or a caller-supplied draw callback for queued popups), with the
// music ducked while one is up and an instruction sound per press. Names are guesses apart from the
// strings.
// Talks to: ovlayout, dashhelper, options, mixer, sound, tutorial.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/sound.h"
#include "game/ilayout.h"
#include "game/textelem.h"
#include "game/v2.h"
#include "game/arrayref.h"

class PopupDrawer {
public:
    virtual ~PopupDrawer(void);  // 0x08 (an OverlayCmd: slot 0 is __dt__10OverlayCmd)
    virtual void Draw(void);  // 0x0C
};

typedef void (*PopupDrawFn)(const char* arg, const char* text);

namespace {
struct PopupDef {
    PopupDef(void) {
        text = "";
        arg = "";
        draw = 0;
        repeat = 0;
        layout = 0;
        drawer = 0;
        tex = -1;
    }
    u8 repeat;            // offset 0x0
    const char* text;     // offset 0x4
    const char* arg;      // offset 0x8
    ILayout* layout;      // offset 0xC
    PopupDrawer* drawer;  // offset 0x10
    s32 tex;              // offset 0x14
    PopupDrawFn draw;     // offset 0x18
};
}  // namespace

template <typename T, int N>
struct FixedArr : ArrayRef<T> {
    FixedArr(void) : ArrayRef<T>(storage, N) {}
    ~FixedArr(void) {}
    T storage[N];
};

extern "C" {
void* memcpy(void* d, const void* s, u32 n);
int strcasecmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);  // debug print
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
ILayout* LoadOverlayLayout(const char* name);  // load layout
s32 LoadTextureByName(const char* name, int flags);
void gxForgetTexture(s32 tex);
int GetMilliseconds(void);  // milliseconds
s64 GetMicroseconds(void);  // time
void DrawLayoutTextF(ILayout* l, const char* name, const char* fmt, ...);
void DrawArtElem(ArtElem* a, u32 color, s32 tex);
void DrawOverlayArc(f32 x, f32 y, f32 w, f32 h, u32 color, int segs, f32 start, f32 step, s32 tex, f32 u0,
                 f32 v0, f32 su, f32 sv);
void DrawBetaPopupStub(int x, int y, int size);
void GetOrSetOptionFloat(int section, const char* name, f32* v);
void SyncOptionInt(void* prefs, const char* name, u32* v);
void SetOptionInt(void* prefs, const char* name, u32 v);
Sound2D* CreateSound2D(const char* name, int flags);
s32 AllocateVolumeHandle(const char* name);
void FreeVolumeHandle(s32* h);
void SetVolumeClamped(s32 h, f32 v);
int GetViewCount(void);
void PausePhysics(void);
void ResumePhysics(void);
int IsPhysicsPaused(void);
void DrawNiceBox(u32 color, f32 x, f32 y, f32 w, f32 h);
void DrawFormattedText(f32 scale, u32 color, u32 flags, f32 x, f32 y, f32 w, const char* fmt, ...);
void DrawFormattedString(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
void PlayDashSounds(void);
void FlushDashDrawing(void);
extern s32 gScreenWidth;  // screen width
void fn_801DE88C(int id);
void DrawBuiltinPopup(int id);
void DismissPopup(void);
}

int IdentGetCurrentSlot(void);

PopupDef gPopupDefs[9];
FixedArr<PopupDef, 8> gQueuedPopups;  // queued popups
u32 gPopupsSeen;          // seen bits
s32 gNextQueuedPopup;          // next queued popup
ValueTable* gPopupTable;  // popups.val
s32 gCurrentPopup;          // current popup
s32 gPopupVolumeHandle;          // music volume handle
Sound2D* gLevelUpSound;     // levelup.sfx
s32 gNextInstructionSound;
Sound2D* gTutorialInstructionSounds[4];  // tut_instr.sfx
s64 gPopupStartTime = -1;     // when the current popup came up

static inline void* Prefs(void) { return (u8*)IdentGetCurrentSlot() + 0xC; }

static inline void DrawRing(f32 y, f32 x, f32 r) {
    DrawOverlayArc(x, y, r, 0.0f, 0xFFC8C800, 1000, 1.5707964f, -6.2831855f / 1000.0f, -1, 0.0f, 0.0f, 1.0f,
                1.0f);
}

extern "C" {

void LoadPopupLayouts(int id) {
    switch (id) {
    case 1:
        gPopupDefs[id].layout = LoadOverlayLayout("betalyt.val");
        break;
    case 2:
        gPopupDefs[id].layout = LoadOverlayLayout("betalyt.val");
        gPopupDefs[id].tex = LoadTextureByName("zonetex.tex", 0);
        break;
    }
}

void fn_801DE88C(int id) {}

void DrawBuiltinPopup(int id) {
    PopupDef* d = &gPopupDefs[id];
    switch (id) {
    case 1:
        DrawLayoutTextF(d->layout, "morphs_enabled", "Nice Landing!");
        break;
    case 2:
        if (GetMilliseconds() / 500 % 2) {
            ArtElem* a = d->layout->FindArt("stuntbar_bg_circle");
            if (a) {
                DrawArtElem(a, -1, d->tex);
                DrawRing(a->pos.y + a->h / 2.0f, a->pos.x + a->w / 2.0f, 0.78f * (a->w / 2.0f));
            }
        }
        break;
    case 3:
        DrawBetaPopupStub(gScreenWidth / 2, 0x6E, 0x32);
        break;
    }
}

void StartPopup(int id, int sound) {
    if (id != 8 || gNextQueuedPopup < gQueuedPopups.count) {
        if (id == 8) {
            memcpy(&gPopupDefs[8], &gQueuedPopups.data[gNextQueuedPopup], sizeof(PopupDef));
            gNextQueuedPopup++;
        }
        gCurrentPopup = id;
        gPopupsSeen |= 1 << id;
        gPopupStartTime = GetMicroseconds();
        if (gLevelUpSound && sound) {
            f32 vol = 1.0f;
            GetOrSetOptionFloat(4, "effects_volume", &vol);
            gLevelUpSound->SetVolume(vol);
            gLevelUpSound->Play();
        }
    }
}

void DismissPopup(void) {
    if (gCurrentPopup == 8) {
        gNextQueuedPopup = 0;
        gQueuedPopups.count = 0;
    }
    gCurrentPopup = 0;
    gPopupsSeen |= 1;
    gPopupStartTime = GetMicroseconds();
}

int FindPopupIndex(const char* name) {
    const char* names[7] = {"none", "nice_landing", "morph_enabled", "morph_activated", "excite_turbo", "excite_jump",
                            "excite_overheat"};
    for (u32 i = 0; i < 7; i++) {
        if (strcasecmp(name, names[i]) == 0) {
            return i;
        }
    }
    return 0;
}

void LoadPopupDefinitions(void) {
    PopupDef* d;
    const char* file;
    SyncOptionInt(Prefs(), "popups_seen", &gPopupsSeen);
    file = "popups.val";
    gPopupTable = TryLoadValueTable(file);
    if (gPopupTable) {
        int i = 0;
        ValueNode* n = gPopupTable->GetChild(0);
        while (n) {
            if (strcasecmp(n->GetName(), "popup") == 0) {
                d = &gPopupDefs[FindPopupIndex(n->GetValue("name"))];
                d->text = n->GetValue("text");
                d->repeat = n->GetBool("repeat", 0);
            }
            n = gPopupTable->GetChild(++i);
        }
    } else {
        DebugPrint("Popup: Couldn't find file %s", file);
    }
    gPopupVolumeHandle = AllocateVolumeHandle("Popup");
    gLevelUpSound = CreateSound2D("levelup.sfx", 0);
    f32 vol = 1.0f;
    GetOrSetOptionFloat(4, "effects_volume", &vol);
    if (gLevelUpSound) {
        gLevelUpSound->SetVolume(vol);
    }
    for (u32 j = 0; j < 4; j++) {
        gTutorialInstructionSounds[j] = CreateSound2D("tut_instr.sfx", 0);
        if (gTutorialInstructionSounds[j]) {
            gTutorialInstructionSounds[j]->SetVolume(vol);
        }
    }
    gNextInstructionSound = 0;
    gCurrentPopup = 0;
    gPopupStartTime = -1;
    for (u32 k = 0; k < 9; k++) {
        LoadPopupLayouts(k);
    }
}

void ClearPopupResources(void) {
    for (u32 i = 0; i < 9; i++) {
        PopupDef* d = &gPopupDefs[i];
        if (d->layout) {
            delete d->layout;
            d->layout = 0;
        }
        if (d->tex != -1) {
            gxForgetTexture(d->tex);
            d->tex = -1;
        }
        fn_801DE88C(i);
    }
    FreeVolumeHandle(&gPopupVolumeHandle);
    if (gLevelUpSound) {
        delete gLevelUpSound;
        gLevelUpSound = 0;
    }
    for (u32 j = 0; j < 4; j++) {
        if (gTutorialInstructionSounds[j]) {
            delete gTutorialInstructionSounds[j];
            gTutorialInstructionSounds[j] = 0;
        }
    }
    if (gPopupTable) {
        FreeValueTable(gPopupTable);
        gPopupTable = 0;
    }
    gCurrentPopup = 0;
    SetOptionInt(Prefs(), "popups_seen", gPopupsSeen);
    gPopupsSeen = 0;
}

void SavePopupSeenFlags(void) {
    SyncOptionInt(Prefs(), "popups_seen", &gPopupsSeen);
    gNextQueuedPopup = 0;
    gQueuedPopups.count = 0;
}

void UpdatePopupPause(void) {
    if (gCurrentPopup) {
        PausePhysics();
        SetVolumeClamped(gPopupVolumeHandle, 0.0f);
    } else if (gPopupStartTime >= 0) {
        ResumePhysics();
        SetVolumeClamped(gPopupVolumeHandle, 1.0f);
        gPopupStartTime = -1;
    }
}

int IsPopupActive(void) { return gCurrentPopup != 0; }

int TryShowPopup(int id, int sound) {
    if ((id == 7 || id == 8) && GetViewCount() == 1 && gCurrentPopup == 0) {
        if (gPopupDefs[id].repeat || !(gPopupsSeen & (1 << id))) {
            StartPopup(id, sound);
            return 1;
        }
    }
    return 0;
}

int DrawPopup(void) {
    if (gCurrentPopup) {
        if (IsPhysicsPaused()) {
            PopupDef* d = &gPopupDefs[gCurrentPopup];
            if (d->draw) {
                d->draw(d->arg, d->text);
            } else {
                DrawNiceBox(-1, -170.0f, 70.0f, 340.0f, 190.0f);
                DrawFormattedText(1.0f, -1, 0xC, 0.0f, 50.0f, 300.0f, "%s", gPopupDefs[gCurrentPopup].text);
                DrawFormattedString(-1, 0xC, "Press A to continue", 1.0f, 0.0f, -200.0f);
                DrawBuiltinPopup(gCurrentPopup);
            }
            if (gPopupDefs[gCurrentPopup].drawer) {
                gPopupDefs[gCurrentPopup].drawer->Draw();
            }
            FlushDashDrawing();
        }
        return 1;
    }
    return 0;
}

int HandlePopupInput(int key) {
    if (gCurrentPopup) {
        if (IsPhysicsPaused()) {
            switch (key) {
            case 0x58:
            case 0xD:
                if (gCurrentPopup == 8 && gNextQueuedPopup < gQueuedPopups.count) {
                    StartPopup(8, 0);
                } else {
                    DismissPopup();
                }
                if (gTutorialInstructionSounds[gNextInstructionSound] &&
                    !gTutorialInstructionSounds[gNextInstructionSound]->playing) {
                    f32 vol = 1.0f;
                    GetOrSetOptionFloat(4, "effects_volume", &vol);
                    gTutorialInstructionSounds[gNextInstructionSound]->SetVolume(vol);
                    gTutorialInstructionSounds[gNextInstructionSound]->Play();
                } else {
                    PlayDashSounds();
                }
                gNextInstructionSound = (gNextInstructionSound + 1) % 4u;
                break;
            }
        }
        return 1;
    }
    return 0;
}

void QueuePopup(const char* arg, const char* text, PopupDrawFn draw, PopupDrawer* drawer) {
    PopupDef* d = &gQueuedPopups.data[gQueuedPopups.count++];
    d->draw = draw;
    d->drawer = drawer;
    d->arg = arg;
    d->text = text;
    d->repeat = 0;
}

}  // extern "C"
