// Gives computer drivers different steering and passing settings along a racing line.
// Track sections can change how far ahead a driver aims, how far the truck wanders sideways and
// when a nearby computer driver may ease off the throttle to make room.
// The truck's distance along the line selects a section. Both ends count. If sections overlap,
// the last matching section in the file wins. Outside those sections the driver uses the line defaults.
// The first transition starts with the line defaults. Later changes blend from the previous
// target settings over three seconds, even if the truck had not yet reached those settings.
// Resetting the driver restores the defaults. The game frees the sections when it no longer needs the line.
// Unused: no US section crosses the lap boundary. Such a section would be split in two.
// Talks to: lineinfo, aidriver, aicar.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/aidriver.h"
#include "game/log.h"
#include "game/moduletag.h"



#include "game/aiexc.h"



// The US events leave the passing, sideways movement, push sensitivity and lookahead multipliers at one.
// The crowding test counts this truck and up to one on each side. That cannot exceed the default limit of ten.
// If the count exceeds a section's lower limit, the bend direction decides which side to check for a computer
// driver. That driver briefly cuts the throttle if its own target speed minus its own speed is below a limit.
// That limit is 30 mph if that driver's own crowding limit is under two trucks, otherwise 10 mph.
// The transition takes three seconds. The landing multiplier starts at one and has no effect on driving.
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

// Reads the sections for this line, keeping the line defaults for any missing settings.
// Unused: a start distance greater than the end distance would split the range at the lap boundary.
// The first part would end at 10000 metres. The part from zero to the end would blend in over 0.1 seconds.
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

// Returns the last matching section's settings, including both endpoints, or the line defaults if none match.
AITune* AIExceptions::Find(f32 lon) {
    for (AIException* e = list; e; e = e->next) {
        bool in = lon >= e->onLon && lon <= e->offLon;
        if (in) {
            return &e->tune;
        }
    }
    return &tune;
}
