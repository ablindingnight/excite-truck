// Loading screen state: the menu state shown while a race loads; it fades the music and the screen
// over its duration.
#include "game/loading.h"
#include "game/common.h"
#include "game/loadscrn.h"
#include "game/uidraw.h"
#include "game/res.h"
#include "game/musicplr.h"
#include "game/kernel.h"
#include "game/homebtn.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/gamedb.h"




#include "game/menustate.h"
#include "game/mathutil.h"

class LoadScreenState : public UICustomControl {
public:
    // ShowKioskLoadScreen records the event, difficulty and menu music volume here.
    // Start is zero and duration is 1000.
    LoadScreenState(EventInfo* event, int difficulty) {
        this->event = event;
        this->difficulty = difficulty;
        start = 0;
        duration = 1000;
        volume = GetMenuMusicVolume();
    }
    // Adds no cleanup at dialog scope exit. Exit stops loading and music and restores the saved volume.
    virtual ~LoadScreenState(void) {}
    // Waits for race.res, starts loading the event at the chosen difficulty and records the fade start time.
    virtual void Enter(void) {
        WaitForResourceSet("race.res");
        LoadingBegin(event, difficulty);
        start = GetMilliseconds();
    }
    // Stops the load screen, clears the music playback flag and restores the saved menu music volume.
    virtual void Exit(void) {
        LoadingStopForLoadScreen();
        StopMusicTrack();
        SetMusicPlayerVolume(volume);
    }
    // Fades the kiosk loading screen's music over one second and finishes only
    // after that second has passed and HOME is inactive.
    virtual void Update(void) {
        s32 elapsed = GetMilliseconds() - start;
        f32 f = 1.0f - (f32)elapsed / (f32)duration;
        SetMusicPlayerVolume(volume * ((0.0f > f) ? 0.0f : f));
        if (elapsed > duration && !IsHomeButtonActive()) {
            Finish(0);
        }
    }
    // Draws the kiosk loading screen under a black overlay that fades out over 950 milliseconds.
    virtual void Draw(void) {
        DrawLoadingFull();
        int a = 255 - ((GetMilliseconds() - start) * 255) / (duration - 50);
        u8 alpha = MaxI(a, 0);
        if (alpha) {
            FillScreen(alpha << 24);
        }
    }

    EventInfo* event;  // offset 0x18
    int difficulty;    // offset 0x1C
    // Milliseconds: Enter's GetMilliseconds() time.
    s32 start;         // offset 0x20
    // Milliseconds the screen stays up while the menu music fades (1000).
    s32 duration;      // offset 0x24
    // Menu music volume to fade from; Exit restores it.
    f32 volume;        // offset 0x28
};

// MenuItem: game/menuitem.h.
// MenuDesc: game/menuitem.h.


void ShowKioskLoadScreen(int track, int eve, int difficulty) {
    LoadScreenState state(FindTrackEvent(track, eve), difficulty);
    MenuItem items[] = {
        MenuItem(NULL, UIMAP_CONTROL, &state, 0, 0),
        sMenuEnd,
    };
    MenuDesc desc = {"loadksk_gc.lyt", items, NULL, 0, 0};
    UIDoMappedDialog(&desc, kUICentred, kUICentred, 1);
}

// Marks loading done and draws one frame of only the loading text on black; ReturnFromRace calls it after UnloadRace.
void FinishLoadingScreen(void) {
    LoadingFinish();
    ValMatrix view;
    ResetTransformMatrix(&view);
    BeginUIFrame(&view);
    FillScreen(0xFF000000);
    DrawLoadingTextOnly();
    FinishUIFrame();
    LoadingNop();
}

