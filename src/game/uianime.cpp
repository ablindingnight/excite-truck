// UI animation sets (0x80236728-0x8023875C, uianime.cpp): a stack of animation states for menu screens.
// Each pushed state loads "a_<screen>.val": keyframed "present"/"unpresent" tracks per UI object
// (offset, alpha, scale over time) and named "special" one-shot animations, and applies them to the UI
// objects by anim_index as the screen transitions in or out. Names are guesses apart from the strings.
// Talks to: uictx, widgetwin, window.
#include <string.h>
#include "game/common.h"
#include "game/gtime.h"
#include "game/uianime.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/vec2.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/strcat.h"
#include "game/uicontext.h"
#include "game/haschild.h"



void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern "C" {
void UIUpdateAnimeContext(s32 style_index, void* style);
const char* GetLastLayoutName(void);
}

extern char gUiAnimFileName[100];  // anim file for the next push (defined after sMenuEnd)

// Its empty ctor makes UiAnimKey's implicit ctor non-trivial: the array new passes a real (weak) ctor, `def` inlines it.
struct KeyBase {
    KeyBase(void) {}
};

struct UiAnimKey : KeyBase {
    f32 t;        // offset 0x0
    f32 alpha;    // offset 0x4
    f32 scale;    // offset 0x8
    ValPoint p;   // offset 0xC
};

struct UiAnimTrack {
    UiAnimTrack(void) {
        id = -1;
        n = 0;
        keys = 0;
    }
    ~UiAnimTrack(void) {
        if (keys) {
            delete[] keys;
        }
        id = -1;
        n = 0;
        keys = 0;
    }
    void Apply(f32 time);  /* Helper name unproven: per-track inline (UiAnimList::Apply EXACT) */
    s32 id;     // offset 0x0
    UiAnimKey* keys;  // offset 0x4
    s32 n;      // offset 0x8
};

struct UiSpecial {
    char name[32];  // offset 0x0
    UiAnimTrack track;    // offset 0x20
    u8 autoEnd;     // offset 0x2C
    u8 active;      // offset 0x2D
    f32 start;      // offset 0x30
};

class UiAnimBase {
public:
    virtual ~UiAnimBase(void) {}
    virtual f32 Length(void) = 0;
    virtual void Apply(f32 t) = 0;
};

class UiAnimList : public UiAnimBase {
public:
    UiAnimList(ValueTable* t, const char* key);
    virtual ~UiAnimList(void);
    virtual f32 Length(void);
    virtual void Apply(f32 t);

    UiAnimTrack* tracks;  // offset 0x4
    s32 n;          // offset 0x8
    f32 len;        // offset 0xC
};

class UiSpecialList : public UiAnimBase {
public:
    UiSpecialList(ValueTable* t);
    virtual ~UiSpecialList(void);
    virtual f32 Length(void);
    virtual void Apply(f32 t);
    void Start(const char* name);
    void StopOthers(int i);
    void Stop(const char* name);
    int State(const char* name);

    UiSpecial* items;  // offset 0x4
    s32 n;           // offset 0x8
};

struct AnimState {
    u8 flags[33];         // offset 0x0 (0x1F: skip present, 0x20: skip unpresent)
    u8 reverse;           // offset 0x21
    AnimState* next;      // offset 0x24
    UiAnimList* present;    // offset 0x28
    UiAnimList* unpresent;  // offset 0x2C
    UiSpecialList* special; // offset 0x30
};



inline void LoadTrack(UiAnimTrack* track, ValueNode* sub) {
    if (sub) {
        UiAnimKey* k;
        ValueNode* node;
        for (int j = 0; (node = sub->GetChildAt(j)) != 0; j++) {
            if (!strcasecmp(node->GetName(), "frame")) {
                track->n++;
            }
        }
        if (track->n > 0) {
            track->keys = new ("ui_anim_frame") UiAnimKey[track->n];
            UiAnimKey def;
            def.t = 0.0f;
            def.scale = 1.0f;
            def.alpha = 1.0f;
            def.p.x = 0.0f;
            def.p.y = 0.0f;
            track->n = 0;
            for (int j = 0; (node = sub->GetChildAt(j)) != 0; j++) {
                if (!strcasecmp(node->GetName(), "frame")) {
                    UiAnimKey* prev = j > 0 ? &track->keys[j - 1] : &def;
                    k = &track->keys[track->n++];
                    k->t = node->GetFloat("t");
                    k->scale = node->GetFloat("scale", prev->scale);
                    k->alpha = node->GetFloat("alpha", prev->alpha);
                    k->p = node->GetPointOr("offset", prev->p);
                }
            }
        } else {
            DebugPrint("ValFileAnim: anim table %d contains no frames", track->id);
        }
    } else {
        DebugPrint("ValFileAnim: no anim table for %d!", track->id);
    }
}

static inline f32 LastTime(const UiAnimTrack* track) { return track->n > 0 ? track->keys[track->n - 1].t : 0.0f; }

inline UiAnimList::UiAnimList(ValueTable* table, const char* key) {
    tracks = 0;
    n = 0;
    len = 0.0f;
    if (table) {
        ValueNode* node;
        for (int i = 0; (node = table->GetChild(i)) != 0; i++) {
            if (!strcasecmp(node->GetName(), "anim")) {
                n++;
            }
        }
        if (n > 0) {
            ValueNode* sub;
            UiAnimTrack* tr;
            tracks = new ("ui_anim") UiAnimTrack[n];
            n = 0;
            for (int i = 0; (node = table->GetChild(i)) != 0; i++) {
                if (!strcasecmp(node->GetName(), "anim") && HasChild(node, key)) {
                    sub = node->FindChild(key);
                    int id = node->GetIntValue("anim_index");
                    tr = &tracks[n];
                    tr->id = id;
                    tr->n = 0;
                    LoadTrack(tr, sub);
                    f32 last = LastTime(&tracks[n]);
                    len = len > last ? len : last;
                    n++;
                }
            }
        } else {
            DebugPrint("ValFileAnimList: file %s contains no anims", gUiAnimFileName);
        }
    } else {
        DebugPrint("ValFileAnimList: couldn't open %s", gUiAnimFileName);
    }
}

inline UiSpecialList::UiSpecialList(ValueTable* table) {
    items = 0;
    n = 0;
    if (table) {
        ValueNode* node;
        int i;
        for (i = 0; (node = table->GetChild(i)) != 0; i++) {
            if (!strcasecmp(node->GetName(), "anim")) {
                ValueNode* s;
                for (int j = 0; (s = node->GetChildAt(j)) != 0; j++) {
                    if (!strcasecmp(s->GetName(), "special")) {
                        n++;
                    }
                }
            }
        }
        if (n > 0) {
            items = new ("ui_anim") UiSpecial[n];
            n = 0;
            for (i = 0; (node = table->GetChild(i)) != 0; i++) {
                if (!strcasecmp(node->GetName(), "anim")) {
                    ValueNode* s;
                    for (int j = 0; (s = node->GetChildAt(j)) != 0; j++) {
                        if (!strcasecmp(s->GetName(), "special")) {
                            UiSpecial* sp = &items[n];
                            sp->autoEnd = s->GetBool("auto_end", 0);
                            SafeStrCopy(sp->name, s->GetValue("name"), 30);
                            sp->active = 0;
                            sp->track.id = node->GetIntValue("anim_index");
                            sp->track.n = 0;
                            LoadTrack(&sp->track, s);
                            n++;
                        }
                    }
                }
            }
        } else {
            DebugPrint("ValFileAnimList: file %s contains no special anims", gUiAnimFileName);
        }
    } else {
        DebugPrint("ValFileAnimList: couldn't open %s", gUiAnimFileName);
    }
}


char gUiAnimFileName[100];  // anim file for the next push
UiAnimList* gPendingPresentAnims;     // pending present anims
UiAnimList* gPendingUnpresentAnims;     // pending unpresent anims
UiSpecialList* gPendingSpecialAnims;  // pending special anims
AnimState* gFirstUiAnimeState;    // stack bottom
AnimState* gCurrentUiAnimeState;    // current state
u8 gUiAnimeStarted;            // started
u8 gPendingUiAnimeReverse;
u8 gPendingUiAnimeNoParentMatch;
u8 gPendingUiAnimeSkipOpen;


// The 2D point class (retail weak __ct__4Vec2Fff): a plain ValPoint with an (x, y) constructor. Its arguments are
// evaluated right to left, so the y lerp is computed first.
static inline ValPoint Lerp2(const ValPoint& a, const ValPoint& b, f32 f) {
    return Vec2(Lerp(a.x, b.x, f), Lerp(a.y, b.y, f));
}

static inline UIContext* MakeObj(ValPoint position, f32 scale, f32 alpha) {
    UIXform pose;
    pose.translation.v[1] = position.y;
    pose.translation.v[0] = position.x;
    pose.translation.v[2] = 0.0f;
    pose.basis.Identity();
    UIContext* context = CreateUIContext(&pose, alpha);
    context->scale = scale;
    return context;
}

static inline UIContext* EvalTrack(UiAnimTrack* track, f32 time) {
    UIContext* obj;
    if (track->n > 0) {
        int k = -1;
        for (int j = 0; j < track->n; j++) {
            if (time >= track->keys[j].t) {
                k = j;
            }
        }
        if (k == -1) {
            obj = MakeObj(track->keys[0].p, track->keys[0].scale, track->keys[0].alpha);
        } else if (k == track->n - 1) {
            obj = MakeObj(track->keys[track->n - 1].p, track->keys[track->n - 1].scale, track->keys[track->n - 1].alpha);
        } else {
            UiAnimKey* a = &track->keys[k];
            UiAnimKey* b = &track->keys[k + 1];
            f32 dt = b->t - a->t;
            dt = dt > 0.0001f ? dt : 0.0001f;
            f32 f = (time - a->t) / dt;
            obj = MakeObj(Lerp2(a->p, b->p, f), Lerp(a->scale, b->scale, f), Lerp(a->alpha, b->alpha, f));
        }
    } else {
        obj = CreateIdentityUIContext();
    }
    return obj;
}

inline void UiAnimTrack::Apply(f32 time) {
    UIContext* obj = EvalTrack(this, time);
    UIUpdateAnimeContext(id, obj);
    DeleteUIContext(obj);
}

extern "C" {

AnimState* CreateAnimSetState(void);
void FreeAnimationState(AnimState* state);
void SetUiAnimFileName(const char* name);
void UiAnimeWindowCallback(int which, f32* out, f32 t);
void LoadPendingUiAnims(const char* name, const char* parent);
void fn_80237A9C(void);
void StartSpecialUiAnimeImpl(const char* name);
void StopSpecialUiAnimeImpl(const char* name);
int GetSpecialUiAnimeStateImpl(const char* name);

void InitUiAnime(void) {
    if (gUiAnimeStarted) {
        GamePanic("uiAnime: system started twice");
    }
    gFirstUiAnimeState = 0;
    gCurrentUiAnimeState = 0;
    gUiAnimeStarted = 1;
}

void ResetUiAnime(void) { gUiAnimeStarted = 0; }

void PushUiAnimeState(void) {
    if (!gFirstUiAnimeState) {
        gCurrentUiAnimeState = gFirstUiAnimeState = CreateAnimSetState();
    } else {
        gCurrentUiAnimeState->next = CreateAnimSetState();
        gCurrentUiAnimeState = gCurrentUiAnimeState->next;
    }
    gCurrentUiAnimeState->flags[0x1F] = gPendingUiAnimeSkipOpen;
    gCurrentUiAnimeState->flags[0x20] = 0;
    gCurrentUiAnimeState->reverse = gPendingUiAnimeReverse || !gPendingUiAnimeNoParentMatch;
    gCurrentUiAnimeState->present = gPendingPresentAnims;
    gCurrentUiAnimeState->unpresent = gPendingUnpresentAnims;
    gCurrentUiAnimeState->special = gPendingSpecialAnims;
    gPendingUiAnimeReverse = 0;
    gPendingUiAnimeNoParentMatch = 0;
    gPendingUiAnimeSkipOpen = 0;
    gPendingPresentAnims = 0;
    gPendingUnpresentAnims = 0;
    gPendingSpecialAnims = 0;
}

void PopAnimState(void) {
    AnimState* cur = gCurrentUiAnimeState;
    if (gFirstUiAnimeState == cur) {
        FreeAnimationState(cur);
        gFirstUiAnimeState = 0;
        gCurrentUiAnimeState = 0;
    } else {
        AnimState* p = gFirstUiAnimeState;
        while (p->next != cur) {
            p = p->next;
        }
        FreeAnimationState(cur);
        gCurrentUiAnimeState = p;
        p->next = 0;
    }
}

void fn_802368B4(int i) {
    if (!gCurrentUiAnimeState->flags[i]) {
        gCurrentUiAnimeState->flags[i] = 1;
    }
}

void SetUiAnimeReverse(void) { gCurrentUiAnimeState->reverse = 1; }

void SetPendingUiAnimeReverse(void) { gPendingUiAnimeReverse = 1; }

int IsUiAnimeForward(void) { return gCurrentUiAnimeState->reverse == 0; }

void SetUiAnimeForward(void) { gCurrentUiAnimeState->reverse = 0; }

void SetUiAnimFile(const char* name) { SetUiAnimFileName(name); }

void UiAnimeTick(int which, f32* out, f32 t) { UiAnimeWindowCallback(which, out, t); }

void LoadUiAnimsForLayout(const char* name) { LoadPendingUiAnims(name, GetLastLayoutName()); }

void fn_80236950(void) { fn_80237A9C(); }

void StartSpecialUiAnime(const char* name) { StartSpecialUiAnimeImpl(name); }

void StopSpecialUiAnime(const char* name) { StopSpecialUiAnimeImpl(name); }

int GetSpecialUiAnimeState(const char* name) { return GetSpecialUiAnimeStateImpl(name); }

void SetUiAnimFileName(const char* name) {
    if (name) {
        SafeStrCopy(gUiAnimFileName, name, 100);
    }
}

void FormatAnimationName(char* dst, int n, const char* name) {
    SafeSprintf(dst, n, "a_%s", name);
    char* dot = strrchr(dst, '.');
    if (dot) {
        *dot = 0;
    }
    StrNCat(dst, ".val", n);
}

void LoadPendingUiAnims(const char* name, const char* parent) {
    if (!gUiAnimFileName[0]) {
        FormatAnimationName(gUiAnimFileName, 100, name);
    }
    ValueTable* table = TryLoadValueTable(gUiAnimFileName);
    if (table) {
        int any = 1;
        if (!strcasecmp(parent, "")) {
            any = 0;
        } else if (table->HasChild("info")) {
            ValueNode* info = table->FindChild("info");
            const char* key;
            const char* val;
            for (int i = 0; info->GetPair(i, &key, &val); i++) {
                if (!strncasecmp(key, "parent", 6) && (!strcasecmp(val, "__any") || !strcasecmp(val, parent))) {
                    any = 0;
                    break;
                }
            }
        }
        if (any) {
            gPendingUiAnimeNoParentMatch = 1;
        }
        gPendingPresentAnims = new ("ui_anim_list") UiAnimList(table, "present");
        gPendingUnpresentAnims = new ("ui_anim_list") UiAnimList(table, "unpresent");
        gPendingSpecialAnims = new ("ui_anim_list") UiSpecialList(table);
        FreeValueTable(table);
    }
    gUiAnimFileName[0] = 0;
}

void fn_80237A9C(void) {}


void UiAnimeWindowCallback(int which, f32* out, f32 t) {
    if (which == 0) {
        out[0] = gCurrentUiAnimeState->present ? gCurrentUiAnimeState->present->Length() : 0.0f;
        out[1] = gCurrentUiAnimeState->unpresent ? gCurrentUiAnimeState->unpresent->Length() : 0.0f;
        if (!gCurrentUiAnimeState->reverse) {
            f32 presentLength = out[0];
            out[0] = out[1];
            out[1] = presentLength;
        }
        if (gCurrentUiAnimeState->flags[0x1F]) {
            out[0] = 0.0f;
        }
        if (gCurrentUiAnimeState->flags[0x20]) {
            out[1] = 0.0f;
        }
    } else {
        if (which == 3) {
            if (gCurrentUiAnimeState->reverse) {
                t = 1.0f - t;
            }
        } else if (!gCurrentUiAnimeState->reverse) {
            t = 1.0f - t;
        }
        AnimState* s = gCurrentUiAnimeState;
        u32 back = which == 3;
        if (back == s->reverse) {
            if (s->unpresent) {
                s->unpresent->Apply(t);
            }
        } else if (s->present) {
            s->present->Apply(t);
        }
        if (gCurrentUiAnimeState->special) {
            gCurrentUiAnimeState->special->Apply(t);
        }
    }
}

AnimState* CreateAnimSetState(void) {
    AnimState* s = new ("AnimeSetStack") AnimState;
    for (int i = 0; i < 33; i++) {
        s->flags[i] = 0;
    }
    s->present = 0;
    s->unpresent = 0;
    s->next = 0;
    return s;
}

void FreeAnimationState(AnimState* state) {
    if (state->present) {
        delete state->present;
    }
    if (state->unpresent) {
        delete state->unpresent;
    }
    if (state->special) {
        delete state->special;
    }
    delete state;
}

// Stops the other specials that animate the same track as special i.
inline void UiSpecialList::StopOthers(int i) {
    for (int j = 0; j < n; j++) {
        if (j != i && items[j].track.id == items[i].track.id) {
            items[j].active = 0;
        }
    }
}

// Starts the special anim `name` (restarting its clock), stopping others on its track.
inline void UiSpecialList::Start(const char* name) {
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(items[i].name, name)) {
            items[i].active = 1;
            items[i].start = GetElapsedSeconds();
            StopOthers(i);
        }
    }
}

void StartSpecialUiAnimeImpl(const char* name) { gCurrentUiAnimeState->special->Start(name); }

// Stops the special anim `name`.
inline void UiSpecialList::Stop(const char* name) {
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(items[i].name, name)) {
            items[i].active = 0;
        }
    }
}

void StopSpecialUiAnimeImpl(const char* name) { gCurrentUiAnimeState->special->Stop(name); }

// 0: `name` is not active, 1: still running, 2: active but past its last key.
inline int UiSpecialList::State(const char* name) {
    int found = 0;
    int running = 0;
    f32 now = GetElapsedSeconds();
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(items[i].name, name)) {
            UiSpecial* s = &items[i];
            if (s->active) {
                found = 1;
                if (LastTime(&s->track) > now - s->start) {
                    running = 1;
                }
            }
        }
    }
    if (found) {
        if (running) {
            return 1;
        }
        return 2;
    }
    return 0;
}

int GetSpecialUiAnimeStateImpl(const char* name) { return gCurrentUiAnimeState->special->State(name); }

}  // extern "C"

// The class methods come after the C interface in retail (.text order).
UiAnimList::~UiAnimList(void) {
    if (tracks) {
        delete[] tracks;
    }
    tracks = 0;
    n = 0;
    len = 0.0f;
}

f32 UiAnimList::Length(void) { return len; }

void UiAnimList::Apply(f32 t) {
    t = MaxF(MinF(1.0f, t), 0.0f);
    f32 time = len * t;
    for (int i = 0; i < n; i++) {
        tracks[i].Apply(time);
    }
}

UiSpecialList::~UiSpecialList(void) {
    if (items) {
        delete[] items;
    }
    items = 0;
    n = 0;
}

f32 UiSpecialList::Length(void) { return 0.0f; }

void UiSpecialList::Apply(f32 t) {
    f32 now = GetElapsedSeconds();
    for (int i = 0; i < n; i++) {
        if (items[i].active) {
            f32 time = now - items[i].start;
            items[i].track.Apply(time);
            if (items[i].autoEnd && time > LastTime(&items[i].track)) {
                items[i].active = 0;
            }
        }
    }
}
