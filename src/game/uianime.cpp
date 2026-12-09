// UI animation sets (0x80236728-0x8023875C, uianime.cpp): a stack of animation states for menu screens.
// Each pushed state loads "a_<screen>.val": keyframed "present"/"unpresent" tracks per UI object
// (offset, alpha, scale over time) and named "special" one-shot animations, and applies them to the UI
// objects by anim_index as the screen transitions in or out. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/strcat.h"
#include "game/uicontext.h"


extern "C" {
int strcasecmp(const char* a, const char* b);
int strncasecmp(const char* a, const char* b, u32 n);
char* strrchr(const char* s, int c);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern "C" {
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
int SafeSprintf(char* buf, int n, const char* fmt, ...);
void UIUpdateAnimeContext(s32 id, void* obj);
const char* GetLastLayoutName(void);
f32 GetElapsedSeconds(void);
void DebugPrint(const char* fmt, ...);
void GamePanic(const char* fmt, ...);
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



inline void LoadTrack(UiAnimTrack* tr, ValueNode* sub) {
    if (sub) {
        UiAnimKey* k;
        ValueNode* f;
        for (int j = 0; (f = sub->GetChildAt(j)) != 0; j++) {
            if (!strcasecmp(f->GetName(), "frame")) {
                tr->n++;
            }
        }
        if (tr->n > 0) {
            tr->keys = new ("ui_anim_frame") UiAnimKey[tr->n];
            UiAnimKey def;
            def.t = 0.0f;
            def.scale = 1.0f;
            def.alpha = 1.0f;
            def.p.x = 0.0f;
            def.p.y = 0.0f;
            tr->n = 0;
            for (int j = 0; (f = sub->GetChildAt(j)) != 0; j++) {
                if (!strcasecmp(f->GetName(), "frame")) {
                    UiAnimKey* prev = j > 0 ? &tr->keys[j - 1] : &def;
                    k = &tr->keys[tr->n++];
                    k->t = f->GetFloat("t");
                    k->scale = f->GetFloat("scale", prev->scale);
                    k->alpha = f->GetFloat("alpha", prev->alpha);
                    k->p = f->GetPointOr("offset", prev->p);
                }
            }
        } else {
            DebugPrint("ValFileAnim: anim table %d contains no frames", tr->id);
        }
    } else {
        DebugPrint("ValFileAnim: no anim table for %d!", tr->id);
    }
}

static inline int HasNode(ValueNode* n, const char* key) { return n->FindChild(key) != 0; }

static inline f32 LastTime(const UiAnimTrack* tr) { return tr->n > 0 ? tr->keys[tr->n - 1].t : 0.0f; }

inline UiAnimList::UiAnimList(ValueTable* t, const char* key) {
    tracks = 0;
    n = 0;
    len = 0.0f;
    if (t) {
        ValueNode* c;
        for (int i = 0; (c = t->GetChild(i)) != 0; i++) {
            if (!strcasecmp(c->GetName(), "anim")) {
                n++;
            }
        }
        if (n > 0) {
            ValueNode* sub;
            UiAnimTrack* tr;
            tracks = new ("ui_anim") UiAnimTrack[n];
            n = 0;
            for (int i = 0; (c = t->GetChild(i)) != 0; i++) {
                if (!strcasecmp(c->GetName(), "anim") && HasNode(c, key)) {
                    sub = c->FindChild(key);
                    int id = c->GetIntValue("anim_index");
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

inline UiSpecialList::UiSpecialList(ValueTable* t) {
    items = 0;
    n = 0;
    if (t) {
        ValueNode* c;
        int i;
        for (i = 0; (c = t->GetChild(i)) != 0; i++) {
            if (!strcasecmp(c->GetName(), "anim")) {
                ValueNode* s;
                for (int j = 0; (s = c->GetChildAt(j)) != 0; j++) {
                    if (!strcasecmp(s->GetName(), "special")) {
                        n++;
                    }
                }
            }
        }
        if (n > 0) {
            items = new ("ui_anim") UiSpecial[n];
            n = 0;
            for (i = 0; (c = t->GetChild(i)) != 0; i++) {
                if (!strcasecmp(c->GetName(), "anim")) {
                    ValueNode* s;
                    for (int j = 0; (s = c->GetChildAt(j)) != 0; j++) {
                        if (!strcasecmp(s->GetName(), "special")) {
                            UiSpecial* sp = &items[n];
                            sp->autoEnd = s->GetBool("auto_end", 0);
                            SafeStrCopy(sp->name, s->GetValue("name"), 30);
                            sp->active = 0;
                            sp->track.id = c->GetIntValue("anim_index");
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
u8 lbl_8055F0C7;


// The 2D point class (retail weak __ct__4Vec2Fff): a plain ValPoint with an (x, y) constructor. Its arguments are
// evaluated right to left, so the y lerp is computed first.
class Vec2 : public ValPoint {
public:
    Vec2(f32 x_, f32 y_) {
        x = x_;
        y = y_;
    }
};

static inline ValPoint Lerp2(const ValPoint& a, const ValPoint& b, f32 f) {
    return Vec2(Lerp(a.x, b.x, f), Lerp(a.y, b.y, f));
}

/* Helper name unproven: identity rotation written through its rows. Retail keeps the pose address in a saved
   register outside the track loop, which only happens when the matrix is filled through a row-typed pointer
   (same fact as betarace IdentityRows). */
static inline void IdentityRot(f32* m) {
    ValVec3* r = (ValVec3*)m;
    r[0].x = 1.0f;
    r[0].y = 0.0f;
    r[0].z = 0.0f;
    r[1].x = 0.0f;
    r[1].y = 1.0f;
    r[1].z = 0.0f;
    r[2].x = 0.0f;
    r[2].y = 0.0f;
    r[2].z = 1.0f;
}

static inline UIContext* MakeObj(ValPoint p, f32 s, f32 a) {
    UIXform pose;
    pose.translation.v[1] = p.y;
    pose.translation.v[0] = p.x;
    pose.translation.v[2] = 0.0f;
    IdentityRot(&pose.basis.x.x);
    UIContext* o = CreateUIContext(&pose, a);
    o->scale = s;
    return o;
}

static inline UIContext* EvalTrack(UiAnimTrack* tr, f32 time) {
    UIContext* obj;
    if (tr->n > 0) {
        int k = -1;
        for (int j = 0; j < tr->n; j++) {
            if (time >= tr->keys[j].t) {
                k = j;
            }
        }
        if (k == -1) {
            obj = MakeObj(tr->keys[0].p, tr->keys[0].scale, tr->keys[0].alpha);
        } else if (k == tr->n - 1) {
            obj = MakeObj(tr->keys[tr->n - 1].p, tr->keys[tr->n - 1].scale, tr->keys[tr->n - 1].alpha);
        } else {
            UiAnimKey* a = &tr->keys[k];
            UiAnimKey* b = &tr->keys[k + 1];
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
void FreeAnimationState(AnimState* s);
void SetUiAnimFileName(const char* name);
void UiAnimeWindowCallback(int which, f32* out, f32 t);
void LoadPendingUiAnims(const char* name, const char* parent);
void fn_80237A9C(void);
void fn_80237DA0(const char* name);
void fn_80237E7C(const char* name);
int fn_80237EFC(const char* name);

void InitUiAnime(void) {
    if (gUiAnimeStarted) {
        GamePanic("uiAnime: system started twice");
    }
    gFirstUiAnimeState = 0;
    gCurrentUiAnimeState = 0;
    gUiAnimeStarted = 1;
}

void fn_80236774(void) { gUiAnimeStarted = 0; }

void PushUiAnimeState(void) {
    if (!gFirstUiAnimeState) {
        gCurrentUiAnimeState = gFirstUiAnimeState = CreateAnimSetState();
    } else {
        gCurrentUiAnimeState->next = CreateAnimSetState();
        gCurrentUiAnimeState = gCurrentUiAnimeState->next;
    }
    gCurrentUiAnimeState->flags[0x1F] = lbl_8055F0C7;
    gCurrentUiAnimeState->flags[0x20] = 0;
    gCurrentUiAnimeState->reverse = gPendingUiAnimeReverse || !gPendingUiAnimeNoParentMatch;
    gCurrentUiAnimeState->present = gPendingPresentAnims;
    gCurrentUiAnimeState->unpresent = gPendingUnpresentAnims;
    gCurrentUiAnimeState->special = gPendingSpecialAnims;
    gPendingUiAnimeReverse = 0;
    gPendingUiAnimeNoParentMatch = 0;
    lbl_8055F0C7 = 0;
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

void fn_80236910(const char* name) { SetUiAnimFileName(name); }

void UiAnimeTick(int which, f32* out, f32 t) { UiAnimeWindowCallback(which, out, t); }

void fn_80236918(const char* name) { LoadPendingUiAnims(name, GetLastLayoutName()); }

void fn_80236950(void) { fn_80237A9C(); }

void StartSpecialUiAnime(const char* name) { fn_80237DA0(name); }

void StopSpecialUiAnime(const char* name) { fn_80237E7C(name); }

int GetSpecialUiAnimeState(const char* name) { return fn_80237EFC(name); }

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
    ValueTable* t = TryLoadValueTable(gUiAnimFileName);
    if (t) {
        int any = 1;
        if (!strcasecmp(parent, "")) {
            any = 0;
        } else if (t->HasChild("info")) {
            ValueNode* info = t->FindChild("info");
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
        gPendingPresentAnims = new ("ui_anim_list") UiAnimList(t, "present");
        gPendingUnpresentAnims = new ("ui_anim_list") UiAnimList(t, "unpresent");
        gPendingSpecialAnims = new ("ui_anim_list") UiSpecialList(t);
        FreeValueTable(t);
    }
    gUiAnimFileName[0] = 0;
}

void fn_80237A9C(void) {}

static inline void Swap(f32& a, f32& b) {
    f32 t = a;
    a = b;
    b = t;
}

void UiAnimeWindowCallback(int which, f32* out, f32 t) {
    if (which == 0) {
        out[0] = gCurrentUiAnimeState->present ? gCurrentUiAnimeState->present->Length() : 0.0f;
        out[1] = gCurrentUiAnimeState->unpresent ? gCurrentUiAnimeState->unpresent->Length() : 0.0f;
        if (!gCurrentUiAnimeState->reverse) {
            Swap(out[0], out[1]);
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

void FreeAnimationState(AnimState* s) {
    if (s->present) {
        delete s->present;
    }
    if (s->unpresent) {
        delete s->unpresent;
    }
    if (s->special) {
        delete s->special;
    }
    delete s;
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

void fn_80237DA0(const char* name) { gCurrentUiAnimeState->special->Start(name); }

// Stops the special anim `name`.
inline void UiSpecialList::Stop(const char* name) {
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(items[i].name, name)) {
            items[i].active = 0;
        }
    }
}

void fn_80237E7C(const char* name) { gCurrentUiAnimeState->special->Stop(name); }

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

int fn_80237EFC(const char* name) { return gCurrentUiAnimeState->special->State(name); }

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
