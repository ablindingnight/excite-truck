// AI push/pass tuning: default tuning from the event's "ai" values and per-track
// "exception" ranges (on_lon..off_lon) that override it; ranges that wrap past the lap end are split in
// two.
// Keys include pushpass_factor and moveout_factor. Talks to: aidriver (event "ai" values).
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/aidriver.h"
#include "game/log.h"
#include "game/moduletag.h"



#include "game/aiexc.h"



// Default tuning: pushpass_factor, moveout_factor, push_sensitivity and checks from the AI tunables (default 1.0,
// 1.0, 1.0 and 10.0), lookahead and landing 1.0, onT 3.0.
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

// Reads each "exception" child: a range on_lon to off_lon plus its own tuning (each tuning key defaults to the
// general tuning). If on_lon is above off_lon the range is split: on_lon to 10000, and 0 to off_lon with onT 0.1.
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
        DebugPrint("ai: track has %d ai-exception%s", i, (i != 1 ? "s" : ""));
    }
}

// Advances the exception list head before deleting each node.
AIExceptions::~AIExceptions(void) {
    while (list) {
        AIException* e = list;
        list = list->next;
        delete e;
    }
}

// The tuning of the latest added exception whose range holds lon (both ends included), else the default tuning.
AITune* AIExceptions::Find(f32 lon) {
    for (AIException* e = list; e; e = e->next) {
        bool in = lon >= e->onLon && lon <= e->offLon;
        if (in) {
            return &e->tune;
        }
    }
    return &tune;
}
