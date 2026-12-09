// Loading screen state (0x802445FC-0x8024497C): the menu state shown while a race loads; it fades
// the music and the screen over its duration. Names are guesses apart from the layout name.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/gamedb.h"
#include "game/menu.h"


void LoadingBegin(EventInfo* info, long difficulty);
void LoadingStop3(void);
void LoadingFinish(void);
void LoadingNop(void);
void DrawLoadingFull(void);
void DrawLoadingTextOnly(void);

struct LoadView {
    u8 pad0[0x38];
};

extern "C" {
f32 GetMenuMusicVolume(void);
void SetMusicPlayerVolume(f32 volume);
void StopMusicTrack(void);
void WaitForResourceSet(const char* name);
s32 GetMilliseconds(void);
int IsHomeButtonActive(void);
void FillScreen(u32 color);
void ResetTransformMatrix(LoadView* v);
void DrawLoadingScreenElements(LoadView* v);
void FinishUIFrame(void);
}

// A menu state; most slots are empty defaults.
#include "game/menustate.h"

class LoadScreenState : public MenuState {
public:
    LoadScreenState(EventInfo* event, int difficulty) {
        this->event = event;
        this->difficulty = difficulty;
        start = 0;
        duration = 1000;
        volume = GetMenuMusicVolume();
    }
    virtual ~LoadScreenState(void) {}
    virtual void Enter(void);
    virtual void Exit(void);
    virtual void Update(void);
    virtual void Draw(void);

    EventInfo* event;  // offset 0x18
    int difficulty;    // offset 0x1C
    s32 start;         // offset 0x20
    s32 duration;      // offset 0x24
    f32 volume;        // offset 0x28
};

// MenuItem: game/menu.h.
// MenuDesc: game/menu.h.
extern "C" int UIDoMappedDialog(MenuDesc* desc, int x, int y, int a);

static MenuItem lbl_80498860;
u32 lbl_8055F220 = ARGB(0x7F, 0, 0, 0);

extern "C" void ShowKioskLoadScreen(int track, int eve, int difficulty) {
    LoadScreenState state(FindTrackEvent(track, eve), difficulty);
    MenuItem items[] = {
        MenuItem(NULL, 5, &state, 0, 0),
        lbl_80498860,
    };
    MenuDesc desc = {"loadksk_gc.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, -999, -999, 1);
}

extern "C" void FinishLoadingScreen(void) {
    LoadingFinish();
    LoadView view;
    ResetTransformMatrix(&view);
    DrawLoadingScreenElements(&view);
    FillScreen(0xFF000000);
    DrawLoadingTextOnly();
    FinishUIFrame();
    LoadingNop();
}

// Puts "race.res" after the vtable in the string pool, as in the original.
struct LoadResources {
    static void Unload(void) { WaitForResourceSet("race.res"); }
};

void LoadScreenState::Enter(void) {
    LoadResources::Unload();
    LoadingBegin(event, difficulty);
    start = GetMilliseconds();
}

void LoadScreenState::Exit(void) {
    LoadingStop3();
    StopMusicTrack();
    SetMusicPlayerVolume(volume);
}

void LoadScreenState::Update(void) {
    s32 elapsed = GetMilliseconds() - start;
    f32 f = 1.0f - (f32)elapsed / (f32)duration;
    SetMusicPlayerVolume(volume * ((0.0f > f) ? 0.0f : f));
    if (elapsed > duration && !IsHomeButtonActive()) {
        Finish(0);
    }
}

void LoadScreenState::Draw(void) {
    DrawLoadingFull();
    int a = 255 - ((GetMilliseconds() - start) * 255) / (duration - 50);
    u8 alpha = (a > 0) ? a : 0;
    if (alpha) {
        FillScreen(alpha << 24);
    }
}

// NonMatching: every function matches, but the target emits the vtable mid-.data (after the first
// function's string) and our compiler always emits it at the end of the unit.
