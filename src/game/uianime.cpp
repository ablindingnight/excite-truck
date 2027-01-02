// Menu animation. Widgets with the same animation index move, scale and fade together.
// 1. Before opening a dialog, try a_<layout name>.val or the file chosen for this opening.
//    Save the tracks for the new window. A nested dialog gets its own set. Closing it frees
//    that set and returns to the previous window's animations.
// 2. The first dialog uses "__first" as the previous layout. Play "present" if the file lists
//    the previous layout as a parent, accepts any parent or the caller requests reverse.
//    Otherwise play "unpresent" backwards. An open window can change direction.
//    On close, Back (result -1) plays "present" backwards. Other results play "unpresent"
//    forwards. No tracks in the selected direction means no delay.
// 3. The longest track in each direction sets the duration. Interpolate position, scale and
//    opacity between frames and hold the end pose of a shorter track.
// 4. Named effects such as the credits fades run on their own clock even while the menu is open.
//    Starting one stops competing effects on the same index. Apply active effects last, replacing
//    the ordinary pose. They keep applying the last frame until stopped unless set to end automatically.
// Unused: an empty previous name would also start "present". An abort could cut closing short, but none is requested.
// Talks to: uiapi, widgetwin, window, uictx, valtable, achview and credits.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/gtime.h"
#include "game/uianime.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/v2.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/strcat.h"
#include "game/uicontext.h"
#include "game/haschild.h"
#include "game/timedkey.h"
#include "game/uiapi.h"
#include "game/swap.h"





extern char gUiAnimFileName[100];  // anim file for the next push (defined after sMenuEnd)

struct UiAnimKey : TimedKey {
    // Frame "alpha", else the key before's (1 for the first); EvalTrack lerps it into the UI context.
    f32 alpha;    // offset 0x4
    // Frame "scale", else the key before's (1 for the first); lerped into the UI context's scale.
    f32 scale;    // offset 0x8
    // Frame "offset" (x, y), else the key before's ((0, 0) for the first); lerped into the context's position.
    V2C p;   // offset 0xC
};

struct UiAnimTrack {
    // Starts an empty animation track with ID -1, zero keys and a null key pointer.
    UiAnimTrack(void) {
        id = -1;
        n = 0;
        keys = 0;
    }
    // Frees the animation keys and restores the track's initial ID, count and pointer.
    ~UiAnimTrack(void) {
        if (keys) {
            delete[] keys;
        }
        id = -1;
        n = 0;
        keys = 0;
    }
    void Apply(f32 time);  /* Per-track inline (UiAnimList::Apply EXACT) */
    s32 id;     // offset 0x0
    // The "frame" keys in child order, from LoadTrack; null when the node has none.
    UiAnimKey* keys;  // offset 0x4
    // Key count; 0 makes EvalTrack give an identity context.
    s32 n;      // offset 0x8
};

struct UiSpecial {
    // The special's "name" (29 chars kept), looked up by StartSpecialUiAnime, Stop and the state query.
    char name[32];  // offset 0x0
    // Keys from the special's own frames, under the parent anim's "anim_index"; starting one stops others on that id.
    UiAnimTrack track;    // offset 0x20
    // "auto_end": go inactive once past the last key; otherwise it holds the last key until Stop.
    u8 autoEnd;     // offset 0x2C
    // On from Start until Stop, another special on the same track, or auto_end; Apply runs only active ones.
    u8 active;      // offset 0x2D
    // GetElapsedSeconds at Start; the track plays at the seconds since.
    f32 start;      // offset 0x30
};

class UiAnimList {
public:
    UiAnimList(ValueTable* table, const char* key);
    virtual ~UiAnimList(void);
    virtual f32 Length(void);
    virtual void Apply(f32 t);

    // One track per "anim" node that has the list's key ("present" or "unpresent"), with its anim_index.
    UiAnimTrack* tracks;  // offset 0x4
    s32 n;          // offset 0x8
    // The longest track's last key time; Apply plays every track at len * t (t 0 to 1).
    f32 len;        // offset 0xC
};

class UiSpecialList {
public:
    UiSpecialList(ValueTable* table);
    virtual ~UiSpecialList(void);
    virtual f32 Length(void);
    virtual void Apply(f32 t);
    void Start(const char* name);
    void StopOthers(int i);
    void Stop(const char* name);
    int State(const char* name);

    // One item per "special" child of every "anim" node, or null with none.
    UiSpecial* items;  // offset 0x4
    s32 n;           // offset 0x8
};

struct AnimState {
    u8 flags[33];         // offset 0x0 (0x1F: no opening time, 0x20: no closing time; see UiAnimeWindowCallback)
    // 1 at push unless only gPendingUiAnimeNoParentMatch is set; picks present or unpresent and t's direction.
    u8 reverse;           // offset 0x21
    // The state pushed after this one; PopAnimState walks the chain to unlink the current one.
    AnimState* next;      // offset 0x24
    // The "present" anims, taken from the pending list at push; reverse decides if they play on open or close.
    UiAnimList* present;    // offset 0x28
    // The "unpresent" anims, taken from the pending list at push; reverse decides if they play on close or open.
    UiAnimList* unpresent;  // offset 0x2C
    // The pending specials at push; named ones start and stop on request, and active ones play on each window callback.
    UiSpecialList* special; // offset 0x30
};



// Read "frame" children in order. Each gives a time. Missing scale, opacity and offset use the previous
// key's values, starting at normal size, full opacity and no shift. The previous key is found by child
// number, though only frames get keys, so another child before a frame can pick an unwritten key or go
// past the array. Missing and empty tracks only call DebugPrint, which produces no output here.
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
            def.p.Set(0.0f, 0.0f);
            track->n = 0;
            for (int j = 0; (node = sub->GetChildAt(j)) != 0; j++) {
                if (!strcasecmp(node->GetName(), "frame")) {
                    UiAnimKey* prev = j > 0 ? &track->keys[j - 1] : &def;
                    k = &track->keys[track->n++];
                    k->t = node->GetFloat("t");
                    k->scale = node->GetFloat("scale", prev->scale);
                    k->alpha = node->GetFloat("alpha", prev->alpha);
                    SetV2(k->p, node->GetPointOr("offset", ValPoint(prev->p)));
                }
            }
        } else {
            DebugPrint("ValFileAnim: anim table %d contains no frames", track->id);
        }
    } else {
        DebugPrint("ValFileAnim: no anim table for %d!", track->id);
    }
}

// Time of the track's last key (0 with none): the list length, special state test and auto end use it.
static inline f32 LastTime(const UiAnimTrack* track) { return track->n > 0 ? track->keys[track->n - 1].t : 0.0f; }

// Builds the key tracks ("present" or "unpresent") of an anim file: one per "anim" node with a key child, its id from
// "anim_index" and its keys from LoadTrack; len is the latest last key time. Logs a missing table or one without anims.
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
                    len = MaxF(len, last);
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

// Builds an item for each "special" child of every "anim" node: its "name", "auto_end", active 0, the track id from
// the parent's "anim_index" and keys from LoadTrack. Logs a missing table or one without specials.
inline UiSpecialList::UiSpecialList(ValueTable* table) {
    items = 0;
    n = 0;
    if (table) {
        ValueNode* node;
        int i;
        // First pass: count every "special" child nested under an "anim" node in the table.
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
            // Second pass: allocate items; set auto_end, name, active = 0 and the track id from the parent's
            // anim_index, and load the track.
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


// The 2D point class: a plain ValPoint with an (x, y) constructor. Its arguments are evaluated right to left, so the
// y lerp is computed first.
static inline ValPoint Lerp2(const ValPoint& a, const ValPoint& b, f32 f) {
    return V2C(Lerp(a.x, b.x, f), Lerp(a.y, b.y, f));
}

// Makes a UIContext at position (z 0, identity rotation) with the given alpha, then sets its scale.
static inline UIContext* MakeObj(ValPoint position, f32 scale, f32 alpha) {
    ValMatrix pose;
    pose.pos.y = position.y;
    pose.pos.x = position.x;
    pose.pos.z = 0.0f;
    pose.rot.Identity();
    UIContext* context = CreateUIContext(&pose, alpha);
    context->scale = scale;
    return context;
}

// Makes a UIContext for the track at time: identity with no keys, else the offset, scale and alpha of the last key with
// t <= time (the first key before any), lerped toward the next key when there is one. The caller deletes it.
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
            obj =
                MakeObj(track->keys[track->n - 1].p, track->keys[track->n - 1].scale, track->keys[track->n - 1].alpha);
        } else {
            UiAnimKey* a = &track->keys[k];
            UiAnimKey* b = &track->keys[k + 1];
            f32 dt = b->t - a->t;
            dt = MaxF(dt, 0.0001f);
            f32 f = (time - a->t) / dt;
            obj = MakeObj(Lerp2(a->p, b->p, f), Lerp(a->scale, b->scale, f), Lerp(a->alpha, b->alpha, f));
        }
    } else {
        obj = CreateIdentityUIContext();
    }
    return obj;
}

// Evaluates the track at the supplied time, updates the UI context for its ID and deletes the temporary context.
inline void UiAnimTrack::Apply(f32 time) {
    UIContext* obj = EvalTrack(this, time);
    UIUpdateAnimeContext(id, obj);
    DeleteUIContext(obj);
}

AnimState* CreateAnimSetState(void);
void FreeAnimationState(AnimState* state);
void SetUiAnimFileName(const char* name);
void UiAnimeWindowCallback(int which, f32* out, f32 t);
void LoadPendingUiAnims(const char* name, const char* parent);
void FinishUiAnimsForLayoutImpl(void);
void StartSpecialUiAnimeImpl(const char* name);
void StopSpecialUiAnimeImpl(const char* name);
int GetSpecialUiAnimeStateImpl(const char* name);

// Clears the UI animation state pointers at startup. Calls GamePanic if already started.
void InitUiAnime(void) {
    if (gUiAnimeStarted) {
        GamePanic("uiAnime: system started twice");
    }
    gFirstUiAnimeState = 0;
    gCurrentUiAnimeState = 0;
    gUiAnimeStarted = 1;
}

// Only clears the started flag; the AnimState stack is kept.
void ResetUiAnime(void) { gUiAnimeStarted = 0; }

// Appends a new AnimState after the current one (or starts the stack) and makes it current, moving the pending
// present, unpresent and special lists into it and gPendingUiAnimeSkipOpen into flags[0x1F]; reverse is set when
// gPendingUiAnimeReverse is set or gPendingUiAnimeNoParentMatch is not. Clears every pending value.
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

// Frees the current AnimState and makes the one before it current with its next cleared, or, when it was the first,
// clears both the first and current pointers. RunWindow calls it as its window closes.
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

// Sets the current animation state's indexed flag to 1 only if it was zero.
void UiAnimeMarkAnimIndex(int i) {
    if (!gCurrentUiAnimeState->flags[i]) {
        gCurrentUiAnimeState->flags[i] = 1;
    }
}

// Sets the current anim state to play reversed; RunWindow calls it when the window result is not -1.
void SetUiAnimeReverse(void) { gCurrentUiAnimeState->reverse = 1; }

// Makes the next pushed anim state start reversed; the achievement views call it.
void SetPendingUiAnimeReverse(void) { gPendingUiAnimeReverse = 1; }

// True when the current anim state is not reversed; PlaySlotUnlockAnimation tests it.
int IsUiAnimeForward(void) { return gCurrentUiAnimeState->reverse == 0; }

// Clears the current state's reverse flag; RunWindow on result -1 and PollMemCardStatus call it.
void SetUiAnimeForward(void) { gCurrentUiAnimeState->reverse = 0; }

// Names the anim file for the next layout load (achievement viewer, credits) through SetUiAnimFileName.
void SetUiAnimFile(const char* name) { SetUiAnimFileName(name); }

// The menus' window fade callback: UiAnimeWindowCallback; set by OpenMappedWindow and many menus.
void UiAnimeTick(int which, f32* out, f32 t) { UiAnimeWindowCallback(which, out, t); }

// Loads the pending anims for the layout, with the last layout as parent; UIDoMappedDialog calls it.
void LoadUiAnimsForLayout(const char* name) { LoadPendingUiAnims(name, GetLastLayoutName()); }

// Calls the empty FinishUiAnimsForLayoutImpl, so does nothing; UIDoMappedDialog calls it after RunWindow.
void FinishUiAnimsForLayout(void) { FinishUiAnimsForLayoutImpl(); }

// Starts a named special anim of the current state (trophy, credits fades, cups, car reveal).
void StartSpecialUiAnime(const char* name) { StartSpecialUiAnimeImpl(name); }

// Stops a named special anim of the current state; SetTrophy and the event path update call it.
void StopSpecialUiAnime(const char* name) { StopSpecialUiAnimeImpl(name); }

// A named special anim's state (0 off, 1 running, 2 past its end); the credits and event path poll it.
int GetSpecialUiAnimeState(const char* name) { return GetSpecialUiAnimeStateImpl(name); }

// Copies a non-null animation filename into the 100-byte buffer. A null argument keeps the previous name.
void SetUiAnimFileName(const char* name) {
    if (name) {
        SafeStrCopy(gUiAnimFileName, name, 100);
    }
}

// Builds the default animation filename by adding a_ before the name, trimming from
// the last dot if present and appending .val.
void FormatAnimationName(char* dst, int n, const char* name) {
    SafeSprintf(dst, n, "a_%s", name);
    char* dot = strrchr(dst, '.');
    if (dot) {
        *dot = 0;
    }
    StrNCat(dst, ".val", n);
}

// Loads the anim file for a layout: gUiAnimFileName if set, else "a_<name>.val" with name's extension dropped. If it
// loads, sets gPendingUiAnimeNoParentMatch unless parent is "" or an "info" key starting with "parent" has the value
// "__any" or parent, and builds the pending present, unpresent and special lists. Always clears gUiAnimFileName.
void LoadPendingUiAnims(const char* name, const char* parent) {
    if (!gUiAnimFileName[0]) {
        FormatAnimationName(gUiAnimFileName, 100, name);
    }
    ValueTable* table = TryLoadValueTable(gUiAnimFileName);
    if (table) {
        int noParentMatch = 1;
        if (!strcasecmp(parent, "")) {
            noParentMatch = 0;
        } else if (table->HasChild("info")) {
            ValueNode* info = table->FindChild("info");
            const char* key;
            const char* val;
            for (int i = 0; info->GetPair(i, &key, &val); i++) {
                if (!strncasecmp(key, "parent", 6) && (!strcasecmp(val, "__any") || !strcasecmp(val, parent))) {
                    noParentMatch = 0;
                    break;
                }
            }
        }
        if (noParentMatch) {
            gPendingUiAnimeNoParentMatch = 1;
        }
        gPendingPresentAnims = new ("ui_anim_list") UiAnimList(table, "present");
        gPendingUnpresentAnims = new ("ui_anim_list") UiAnimList(table, "unpresent");
        gPendingSpecialAnims = new ("ui_anim_list") UiSpecialList(table);
        FreeValueTable(table);
    }
    gUiAnimFileName[0] = 0;
}

// Does nothing; FinishUiAnimsForLayout is its only caller.
void FinishUiAnimsForLayoutImpl(void) {}


// Window fade callback (via UiAnimeTick) for the current AnimState. For which 0 it writes the present and unpresent
// lengths to out[0] and out[1] (swapped unless reverse; zeroed by flags[0x1F] and flags[0x20]). Otherwise it applies
// unpresent at 1 - t when (which == 3) equals reverse, else present at t, then the special list.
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

// Allocates an AnimState (tag "AnimeSetStack") with its 33 flags cleared and present, unpresent and next set to 0.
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

// Deletes the state's present, unpresent and special lists when set, then the state.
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

// StartSpecialUiAnime's body: UiSpecialList::Start on the current state's special list.
void StartSpecialUiAnimeImpl(const char* name) { gCurrentUiAnimeState->special->Start(name); }

// Stops the special anim `name`.
inline void UiSpecialList::Stop(const char* name) {
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(items[i].name, name)) {
            items[i].active = 0;
        }
    }
}

// StopSpecialUiAnime's body: UiSpecialList::Stop on the current state's special list.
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

// GetSpecialUiAnimeState's body: UiSpecialList::State on the current state's special list.
int GetSpecialUiAnimeStateImpl(const char* name) { return gCurrentUiAnimeState->special->State(name); }

// The class methods come after the C interface.
UiAnimList::~UiAnimList(void) {
    if (tracks) {
        delete[] tracks;
    }
    tracks = 0;
    n = 0;
    len = 0.0f;
}

// The list's length in seconds (the latest last key); the window callback reads it for present and unpresent.
f32 UiAnimList::Length(void) { return len; }

// Clamps t to [0, 1] and applies each track at len times t.
void UiAnimList::Apply(f32 t) {
    t = Clamp(t, 0.0f, 1.0f);
    f32 time = len * t;
    for (int i = 0; i < n; i++) {
        tracks[i].Apply(time);
    }
}

// Deletes the items array if present, then clears both the pointer and the count.
UiSpecialList::~UiSpecialList(void) {
    if (items) {
        delete[] items;
    }
    items = 0;
    n = 0;
}

// Unused: nothing asks the special list for its length (only present and unpresent are asked). Returns 0.
f32 UiSpecialList::Length(void) { return 0.0f; }

// For each active item, applies its track at the time since its start (t is unused); an item with autoEnd set is made
// inactive once that time passes the track's last key.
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
