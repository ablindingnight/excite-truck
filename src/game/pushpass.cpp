// AI push/pass tuning (0x8013A264-0x8013A660): default tuning from the event's "ai" values and per-track
// "exception" ranges (on_lon..off_lon) that override it; ranges that wrap past the lap end are split in
// two. Names are guesses apart from the value keys.
// Keys include pushpass_factor and moveout_factor. Talks to: aidriver (event "ai" values).
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
void DebugPrint(const char* fmt, ...);  // debug print
f32 GetAiTunable(const char* key, f32 def);
}

void* operator new(size_t size, const char* tag);

#include "game/aiexc.h"

static inline const char* Plural(int n) { return n != 1 ? "s" : ""; }


AIExceptions::AIExceptions(void) {
    tune.passout = GetAiTunable("pushpass_factor", 1.0f);
    tune.moveout = GetAiTunable("moveout_factor", 1.0f);
    tune.pushSens = GetAiTunable("push_sensitivity", 1.0f);
    tune.checks = GetAiTunable("checks", 10.0f);
    tune.lookahead = 1.0f;
    tune.landing = 1.0f;
    tune.onT = 3.0f;
    list = 0;
}

void AIExceptions::Load(ValueNode* node) {
    if (node) {
        ValueNode* c;
        int i;
        for (i = 0; (c = node->GetChildAt(i)) != 0; i++) {
            if (!strcasecmp(c->GetName(), "exception")) {
                AIException* e = new ("AIException") AIException;
                e->onLon = c->GetFloat("on_lon");
                e->offLon = c->GetFloat("off_lon");
                e->tune.onT = c->GetFloat("on_t", tune.onT);
                e->tune.moveout = c->GetFloat("moveout", tune.moveout);
                e->tune.passout = c->GetFloat("passout", tune.passout);
                e->tune.pushSens = c->GetFloat("push_sensitivity", tune.pushSens);
                e->tune.lookahead = c->GetFloat("lookahead_f", tune.lookahead);
                e->tune.checks = c->GetFloat("checks", tune.checks);
                e->tune.landing = c->GetFloat("landing_f", tune.landing);
                e->next = list;
                list = e;
                if (e->onLon > e->offLon) {
                    AIException* w = new ("AIException") AIException(*e);
                    e->offLon = 10000.0f;
                    w->onLon = 0.0f;
                    w->tune.onT = 0.1f;
                    w->next = list;
                    list = w;
                }
            }
        }
        DebugPrint("ai: track has %d ai-exception%s", i, Plural(i));
    }
}

AIExceptions::~AIExceptions(void) {
    while (list) {
        AIException* e = list;
        list = list->next;
        delete e;
    }
}

AITune* AIExceptions::Find(f32 lon) {
    for (AIException* e = list; e; e = e->next) {
        bool in = false;
        if (lon >= e->onLon && lon <= e->offLon) {
            in = true;
        }
        if (in) {
            return &e->tune;
        }
    }
    return &tune;
}
