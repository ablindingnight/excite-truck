// Sound manager: every live sound sorted by sound class, the
// listeners, the voice budget per class for the current quality setting, the one-shot sounds that
// are freed when they stop, and creating device sounds through the mixer.
// Runs as the "SoundManager::Update" background task; also cleans up one-shot sounds.
// Talks to: sound, mixer, voicesnd, bg, kernel.
#include "game/bg.h"

class GameSound;
struct Listener;
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/cammgr.h"
#include "game/kernel.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/soundmgr.h"
#include "game/bgobject.h"
#include "game/mixer.h"
#include "game/sound.h"
#include "game/math_types.h"
#include "macros.h"





#include "game/listener.h"

// Voices per sound class for one quality setting.
struct VoiceBudget {
    s32 total;     // offset 0x0
    // The most voices for each of the 9 sound classes.
    s32 cls[9];    // offset 0x4
    // Never read.
    s32 unk28;     // offset 0x28
};

// DUMP_DATA gVoiceBudgets {s32,s32[9],s32}
const VoiceBudget gVoiceBudgets[3] = {
#include "dumpdata/gVoiceBudgets.inc"
};

ValMatrix gDefaultListenerMtx;
ValVec3 gDefaultListenerVel;


// Empty startup hook called before the sound manager allocates its list and starts the mixer.
void OnSoundManagerInit(void) {}

// Only UI sounds ignore the effects volume setting.
int IsUnscaledSoundClass(int cls) {
    switch (cls) {
    case kSndClassUi:
        return 1;
    }
    return 0;
}

// Starts the sound list with a null first pointer and a count of zero.
SoundList::SoundList(void) {
    first = NULL;
    count = 0;
}

// Sets up the table of up to 240 sounds, grouped by class, the four listeners (all at the origin to start), and the
// background task that runs Update.
SoundManager::SoundManager(Mixer* mixer) {
    OnSoundManagerInit();
    all.first = new ("SoundManager::snd_tab") GameSound*[0xF0];
    all.count = 0;
    this->mixer = mixer;
    memset(listeners, 0, sizeof(listeners));
    primaryOnly = 0;
    gDefaultListenerMtx.rot.Identity();
    gDefaultListenerMtx.pos.Set(0.0f, 0.0f, 0.0f);
    gDefaultListenerVel.x = 0.0f;
    gDefaultListenerVel.y = 0.0f;
    gDefaultListenerVel.z = 0.0f;
    numListeners = 1;
    Listener l = {-100, &gDefaultListenerMtx, &gDefaultListenerVel};
    for (int i = 0; i < 4; i++) {
        SetListener(l, i);
    }
    memset(oneShots, 0, sizeof(oneShots) + sizeof(numOneShots));
    for (int c = 0; c < kSndClassCount; c++) {
        classes[c].first = all.first;
    }
    lastUpdate = 0;
    RegisterBgTaskObject(this, "SoundManager::Update");
    enabled = mixer->Begin();
}

// Clears one-shots, passes leftover sound names to silent DebugPrint and frees the table. Ends the mixer if
// present, removes this manager from the background objects and clears enabled.
SoundManager::~SoundManager(void) {
    ClearOneShots();
    for (int i = 0; i < all.count; i++) {
        DebugPrint("undestroyed sound: %s", all.first[i]->name);
    }
    if (all.first) {
        delete[] all.first;
        all.first = NULL;
    }
    all.count = 0;
    if (mixer) {
        mixer->End();
    }
    RemoveBgObject(this);
    enabled = 0;
}

// Unused mixer slot at 0x40. The default implementation does nothing.
void Mixer::vf40(void) {}

// Unused mixer slot at 0x44. The default implementation does nothing.
void Mixer::vf44(void) {}

// Copies the listener record into slot i, keeping references to its pose and velocity.
void SoundManager::SetListener(const Listener& listener, int i) { listeners[i] = listener; }

// Sets how many entries in the listener array the manager passes to each sound's cull and step calls.
void SoundManager::SetListenerCount(s32 n) { numListeners = n; }

// Unused default mixer hook. Leaves all sounds alone.
void Mixer::StopAll(void) {}

// One update: work out which sounds are active, sort each class, share out the voices, update every sound, check the
// playing count, and free finished one-shot sounds.
void SoundManager::Process(void) {
    int i;
    for (i = 0; i < all.count; i++) {
        all.first[i]->Cull(listeners, numListeners);
    }
    SortClasses();
    Allocate();
    for (i = 0; i < all.count; i++) {
        all.first[i]->Step(listeners, numListeners);
    }
    CheckPlaying();
    ReapOneShots();
}

// Lets Update work at most once every 16 ms.
int SoundManager::Throttle(void) {
    s32 now = GetMilliseconds();
    if (now - lastUpdate <= 16) {
        return 0;
    }
    lastUpdate = now;
    return 1;
}

// When more than 16 ms have elapsed since the last update, processes sounds then passes the listeners to the mixer.
void SoundManager::Update(void) {
    if (Throttle()) {
        Process();
        mixer->SetListeners(listeners);
    }
}

// Deletes the one-shot sounds, clears their slots and resets the count.
void SoundManager::ClearOneShots(void) {
    for (int i = 0; i < numOneShots; i++) {
        delete oneShots[i];
        oneShots[i] = NULL;
    }
    numOneShots = 0;
}

// Deletes one-shot sounds that have stopped (device state 3).
void SoundManager::ReapOneShots(void) {
    for (int i = 0; i < numOneShots;) {
        if (oneShots[i]->dev->State() == 3) {
            delete oneShots[i];
            numOneShots--;
            memmove(oneShots + i, oneShots + i + 1, (numOneShots - i) * sizeof(GameSound*));
        } else {
            i++;
        }
    }
}

// Shares the quality setting's voice budget among the classes. Each class asks for one voice per active sound and gets
// its own limit per round; leftover voices are offered again to the classes that still want more, so a class can end
// up above
// its limit. Within a class the first sounds (loudest first in the sorted classes) get voices and the rest are
// paused. With primaryOnly set, only the UI class is considered.
void SoundManager::Allocate(void) {
    int q = GetSoundQuality();
    int avail = gVoiceBudgets[q].total;
    int want[9];
    int got[9];
    int done;
    memset(want, 0, sizeof(want));
    if (avail > 0) {
        for (int c = 0; c < kSndClassCount; c++) {
            want[c] = 0;
            if (!primaryOnly || c == kSndClassUi) {
                int n = classes[c].count;
                for (int k = 0; k < n; k++) {
                    if (classes[c].first[k]->active) {
                        want[c]++;
                    }
                }
            }
        }
    }
    memset(got, 0, sizeof(got));
    do {
        done = 1;
        for (int c = 0; avail > 0 && c < kSndClassCount; c++) {
            if (want[c]) {
                int lim = MIN(gVoiceBudgets[q].cls[c], avail);
                if (want[c] > lim) {
                    avail -= lim;
                    done = 0;
                    got[c] += lim;
                    want[c] -= got[c];
                } else {
                    got[c] += want[c];
                    avail -= want[c];
                    want[c] = 0;
                }
            }
        }
    } while (!done && avail > 0);
    for (int c = 0; c < kSndClassCount; c++) {
        SoundList* l = &classes[c];
        int n = l->count;
        for (int k = 0; k < n; k++) {
            GameSound* s = l->first[k];
            if (s->active) {
                if (got[c] == 0) {
                    s->paused = 1;
                } else {
                    got[c]--;
                    s->paused = 0;
                }
            } else {
                s->paused = 1;
            }
        }
    }
}

// Stops the game with an error if more sounds are playing than the quality setting allows.
void SoundManager::CheckPlaying(void) {
    int max = gVoiceBudgets[GetSoundQuality()].total;
    int playing = 0;
    for (int i = 0; i < all.count; i++) {
        if (all.first[i]->dev->State() == 1) {
            playing++;
        }
    }
    if (playing > max) {
        GamePanic("Hey I suck!  playing > max_sounds (%d > %d)", playing, max);
    }
}

// Sort order: louder first. Engine and tire squeal sounds of the camera's target car come first in their class.
static int Louder(GameSound* a, GameSound* b) {
    f32 pb = ((Sound3D*)b)->gain;
    f32 pa = ((Sound3D*)a)->gain;
    int gt = pa > pb;
    if (a->cls == b->cls && (a->cls == kSndClassEngine || a->cls == kSndClassTireSqueal)) {
        int p = GetCameraTarget(0);
        int bp = p == b->player;
        return p == a->player || (!bp && gt);
    }
    return gt;
}

// Insertion sort of one class's sounds, loudest first.
void SoundManager::SortClass(SoundList* sound_list) {
    int n;
    GameSound** a;
    a = sound_list->first;
    n = sound_list->count;
    for (int i = 1; i < n; i++) {
        GameSound* x = a[i];
        int j = i;
        while (j > 0 && Louder(x, a[j - 1])) {
            a[j] = a[j - 1];
            j--;
        }
        a[j] = x;
    }
}

// Sorts the engine, tire squeal, crash, engine start and wind classes; UI, countdown, 2D engine and gear change
// sounds are never sorted.
void SoundManager::SortClasses(void) {
    for (int c = 0; c < kSndClassCount; c++) {
        switch (c) {
        case kSndClassUi:
        case kSndClassCountdown:
        case kSndClassEngine2D:
        case kSndClassGearChange:
            break;
        case kSndClassEngine:
        case kSndClassTireSqueal:
        case kSndClassCrash:
        case kSndClassEngineStart:
        case kSndClassWind:
            SortClass(&classes[c]);
            break;
        default:
            GamePanic("%s/%d: Invalid soundclass! (%s)", "soundmgr.cpp", 613, GetSoundClassName(c));
            break;
        }
    }
}

// Empty check called after the sound manager inserts a sound and updates the counts.
void SoundManager::Check(void) {}

// Inserts a sound at the start of its class's slice of the table and shifts the later classes up by one.
void SoundManager::Add(GameSound* s) {
    const int cls = s->GetClass();
    memmove(classes[cls].first + 1, classes[cls].first,
            (all.count - (classes[cls].first - all.first)) * sizeof(GameSound*));
    for (int c = cls + 1; c < kSndClassCount; c++) {
        classes[c].first++;
    }
    *classes[cls].first = s;
    classes[cls].count++;
    all.count++;
    Check();
}

// Inserts a 2D sound at the front of its class in the manager's shared sound list.
void SoundManager::Add2D(GameSound* s) { Add(s); }

// Registers a 3D sound in the same class lists as 2D sounds, ahead of older entries in its class.
void SoundManager::Add3D(GameSound* s) { Add(s); }

// Engine, tire squeal, crash, engine start and wind sounds are placed in 3D space.
int SoundManager::IsPositional(int cls) {
    switch (cls) {
    case kSndClassEngine:
    case kSndClassTireSqueal:
    case kSndClassCrash:
    case kSndClassEngineStart:
    case kSndClassWind:
        return 1;
    }
    return 0;
}

// Takes a sound out of its class slice; it is an error if it is not there.
void SoundManager::Remove(GameSound* sound) {
    const int cls = sound->GetClass();
    GameSound** p = NULL;
    for (int i = 0; i < classes[cls].count; i++) {
        if (classes[cls].first[i] == sound) {
            p = &classes[cls].first[i];
            break;
        }
    }
    if (p) {
        all.count--;
        classes[cls].count--;
        memmove(p, p + 1, (all.count - (p - all.first)) * sizeof(GameSound*));
        for (int c = cls + 1; c < kSndClassCount; c++) {
            classes[c].first--;
        }
    } else {
        GamePanic("SoundManager::Remove(): Can't find sound (%s).", sound->name);
    }
}

// Makes the device sound for a class: 3D when the mixer supports it and the class is positional (mode 0), else
// panned (mode 1) when the mixer can pan, else plain (mode 2). A mixer with noPositional set gets plain sounds for
// non-positional classes.
Sound* SoundManager::Create(const char* desc, int cls) {
    int mode = IsPositional(cls);
    int unscaled = IsUnscaledSoundClass(cls);  // UI sounds ignore the effects volume (VoiceSound::unscaled)
    MixerCaps* caps = mixer->Caps();
    Sound* d;
    if (!caps->noPositional || mode) {
        if (caps->has3D && mode) {
            mode = 0;
        } else {
            mode = 2;
            if (caps->hasPan) {
                mode = 1;
            }
        }
        d = mixer->CreateSound(desc, mode, unscaled);
        if (mode == 0 && d == NULL) {
            DebugPrint("Creating 3d sound failed.  Supposed to be impossible.");
            d = mixer->CreateSound(desc, 1, unscaled);
        }
    } else {
        d = mixer->CreateSound(desc, 2, unscaled);
    }
    return d;
}

// Requests a 2D sound. The factory passes mode 1 to the voice mixer for every class, and the mixer ignores it.
Sound* SoundManager::Create2D(const char* desc, int cls) { return Create(desc, cls); }

// Requests a device for a 3D sound. Neither registered mixer advertises 3D support, so the mode 0 retry path is idle.
Sound* SoundManager::Create3D(const char* desc, int cls) { return Create(desc, cls); }

// Calls the device sound's virtual destroy method after the manager removes the game sound from its list.
void SoundManager::ReleaseSound(Sound* sound) { sound->Destroy(); }
