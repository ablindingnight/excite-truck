// Sound manager (0x80207960-0x80208A18, soundmgr.cpp): every live sound sorted by sound class, the
// listeners, the voice budget per class for the current quality setting, the one-shot sounds that
// are freed when they stop, and creating device sounds through the mixer. Names are guesses apart
// from the file name and messages.
// Runs as the "SoundManager::Update" background task; also cleans up one-shot sounds.
// Talks to: sound, mixer, voicesnd, bg, kernel.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/soundmgr.h"
#include "game/bgobject.h"
#include "game/mixer.h"
#include "game/sound.h"
#include "game/math_types.h"
#include "macros.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
void* memmove(void* dst, const void* src, size_t n);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
s32 GetMilliseconds(void);                   // milliseconds
s32 GetSoundQuality(void);                   // sound quality
int GetCameraTarget(int a);                  // local player
const char* GetSoundClassName(int cls);        // sound class name
}

void* operator new[](size_t size, const char* tag);

extern "C" {
void RegisterBgTaskObject(BgObject* obj, const char* name);
void RemoveBgObject(BgObject* obj);
}

extern "C" {
void UpdateSoundActive(GameSound* s, void* listeners, s32 n);
void UpdateGameSound(GameSound* s, void* listeners, s32 n);
}

#include "game/listener.h"

// Voices per sound class for one quality setting.
struct VoiceBudget {
    s32 total;     // offset 0x0
    s32 cls[9];    // offset 0x4
    s32 unk28;     // offset 0x28
};

// DUMP_DATA gVoiceBudgets {s32,s32[9],s32}
const VoiceBudget gVoiceBudgets[3] = {
#include "dumpdata/gVoiceBudgets.inc"
};

ValMatrix gDefaultListenerMtx;
ValVec3 gDefaultListenerVel;

// Identity pose (retail-proven cast, user 2026-11-16: genuine, spelling unproven). Retail keeps one resolved base register for
// all twelve stores; a plain m->basis.x.x store takes a split @ha/@l address for offset 0. Aids audit 2026-11-16:
// the base must come through a pointer CAST: eleven cast-free spellings (direct members, m->basis decay,
// &m->basis.x, row setter inline, accessor returning basis, reference parameter, Mat3::SetScale through Mat())
// all score 96.24, every cast spelling ((ValVec3*)m rows, (f32*)m, a same-type (ValMatrix*)m, Mat() bound to a
// reference) is exact. So retail's source had a cast here; which one is unknown. This spelling reuses the
// documented ValMatrix::Mat() view instead of a cast of its own.
static inline void Ident(ValMatrix* m) {
    Mat3& r = m->Mat();
    r.Identity();
    m->origin.x = 0.0f;
    m->origin.y = 0.0f;
    m->origin.z = 0.0f;
}

static inline void Zero(ValVec3* v) {
    v->x = 0.0f;
    v->y = 0.0f;
    v->z = 0.0f;
}

extern "C" {

void fn_80207960(void) {}

int IsUnscaledSoundClass(int cls) {
    switch (cls) {
    case kSndClassUi:
        return 1;
    }
    return 0;
}

}  // extern "C"

SoundList::SoundList(void) {
    first = NULL;
    count = 0;
}

SoundManager::SoundManager(Mixer* mixer) {
    fn_80207960();
    all.first = new ("SoundManager::snd_tab") GameSound*[0xF0];
    all.count = 0;
    this->mixer = mixer;
    memset(listeners, 0, sizeof(listeners));
    primaryOnly = 0;
    Ident(&gDefaultListenerMtx);
    Zero(&gDefaultListenerVel);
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

void Mixer::vf40(void) {}

void Mixer::vf44(void) {}

void SoundManager::SetListener(const Listener& l, int i) { listeners[i] = l; }

void SoundManager::SetListenerCount(s32 n) { numListeners = n; }

void Mixer::StopAll(void) {}

void SoundManager::Process(void) {
    int i;
    for (i = 0; i < all.count; i++) {
        UpdateSoundActive(all.first[i], listeners, numListeners);
    }
    SortClasses();
    Allocate();
    for (i = 0; i < all.count; i++) {
        UpdateGameSound(all.first[i], listeners, numListeners);
    }
    CheckPlaying();
    ReapOneShots();
}

int SoundManager::Throttle(void) {
    s32 now = GetMilliseconds();
    if (now - lastUpdate <= 16) {
        return 0;
    }
    lastUpdate = now;
    return 1;
}

void SoundManager::Update(void) {
    if (Throttle()) {
        Process();
        mixer->SetListeners(listeners);
    }
}

void SoundManager::ClearOneShots(void) {
    for (int i = 0; i < numOneShots; i++) {
        delete oneShots[i];
        oneShots[i] = NULL;
    }
    numOneShots = 0;
}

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

void SoundManager::SortClass(SoundList* l) {
    int n;
    GameSound** a;
    a = l->first;
    n = l->count;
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

void SoundManager::Check(void) {}

void SoundManager::Add(GameSound* s) {
    const struct { int index; } cls = { s->cls };
    memmove(classes[cls.index].first + 1, classes[cls.index].first,
            (all.count - (classes[cls.index].first - all.first)) * sizeof(GameSound*));
    for (int c = cls.index + 1; c < kSndClassCount; c++) {
        classes[c].first++;
    }
    *classes[cls.index].first = s;
    classes[cls.index].count++;
    all.count++;
    Check();
}

void SoundManager::Add2(GameSound* s) { Add(s); }

void SoundManager::Add3(GameSound* s) { Add(s); }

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

void SoundManager::Remove(GameSound* s) {
    const struct { int index; } cls = { s->cls };
    GameSound** p = NULL;
    for (int i = 0; i < classes[cls.index].count; i++) {
        if (classes[cls.index].first[i] == s) {
            p = &classes[cls.index].first[i];
            break;
        }
    }
    if (p) {
        all.count--;
        classes[cls.index].count--;
        memmove(p, p + 1, (all.count - (p - all.first)) * sizeof(GameSound*));
        for (int c = cls.index + 1; c < kSndClassCount; c++) {
            classes[c].first--;
        }
    } else {
        GamePanic("SoundManager::Remove(): Can't find sound (%s).", s->name);
    }
}

Sound* SoundManager::Create(void* desc, int cls) {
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
        d = mixer->CreateSound((const char*)desc, mode, unscaled);
        if (mode == 0 && d == NULL) {
            DebugPrint("Creating 3d sound failed.  Supposed to be impossible.");
            d = mixer->CreateSound((const char*)desc, 1, unscaled);
        }
    } else {
        d = mixer->CreateSound((const char*)desc, 2, unscaled);
    }
    return d;
}

Sound* SoundManager::Create2(void* desc, int cls) { return Create(desc, cls); }

Sound* SoundManager::Create3(void* desc, int cls) { return Create(desc, cls); }

void SoundManager::ReleaseSound(Sound* s) { s->Destroy(); }
