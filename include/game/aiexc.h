#ifndef GAME_AIEXC_H
#define GAME_AIEXC_H
// Steering and passing settings for a racing line. The computer driver uses distance along the line
// to choose between the line defaults and the track's sections.
#include "game/common.h"

// The AI driver blends these settings for passing and lookahead as it moves along the line.
struct AITune {
    // Seconds to blend into these settings. All shipped sections use three seconds.
    f32 onT;        // offset 0x0
    // Moveout multiplier for five car widths. Track exceptions override moveout_factor and blend into the current
    // value.
    f32 moveout;    // offset 0x4
    // Scales the passing bias added to the AI side offset. Track exceptions override the pushpass_factor default.
    f32 passout;    // offset 0x8
    // Extends the upper pass blend distance by 0.8 car lengths per unit. The lower distance stays one car length.
    f32 pushSens;   // offset 0xC
    // Multiplier on the calculated lookahead time. It starts at one and a line exception can override it.
    f32 lookahead;  // offset 0x10
    // The lift test compares valid sides plus one with the integer part. The speed gap uses the float threshold 2.
    f32 checks;     // offset 0x14
    // The base value (1) supplies the landing_f fallback and reset copy. Neither result affects AI driving.
    f32 landing;    // offset 0x18
};

// One entry in the AIExceptions list, pairing an inclusive travel range with its AI tuning.
struct AIException {
    // Distance along the racing line where these settings start, including the start point.
    f32 onLon;          // offset 0x0
    // Last distance along the line where these settings apply, including the endpoint.
    f32 offLon;         // offset 0x4
    // Missing settings inherit the line defaults. No shipped section needs the split at the lap boundary.
    AITune tune;        // offset 0x8
    // Previous list head. Find uses the first matching range, so later loads take priority over earlier matches.
    AIException* next;  // offset 0x24
};

// LineInfo's AI tuning. Find takes the newest matching range or falls back to the default.
class AIExceptions {
public:
    AIExceptions(void);
    ~AIExceptions(void);
    void Load(ValueNode* node);
    AITune* Find(f32 lon);

    // New exceptions go at the head. The first range containing the position wins, including either endpoint.
    AIException* list;  // offset 0x0
    // Default tune, from the AI tunables pushpass_factor, moveout_factor, push_sensitivity and checks (lookahead 1).
    AITune tune;        // offset 0x4
};

// A track's line tuning (lineinfo.cpp fills it from lineinfo.val; IdealLineRes::blips points at it). The value keys are
// the game's.
struct LineParams {
    // First lookahead time for the curvature blend. The driver scales the result by its lookahead setting.
    f32 minT;      // offset 0x0
    // Second lookahead time for the curvature blend. Zero curvature selects this end for a positive length.
    f32 maxT;      // offset 0x4
    // Minimum initial distance ahead. The driver takes the larger of this and speed times lookahead time.
    f32 minDist;   // offset 0x8
    // Multiplies current speed to extend the curvature sample distance. The default of zero leaves curvDist alone.
    f32 curvT;     // offset 0xC
    // Base distance ahead for sampling line curvature. The driver adds curvT times current speed.
    f32 curvDist;  // offset 0x10
};

// Tuning for a named line, referenced by IdealLineRes and the AI driver.
// Groups lookahead parameters with exceptions along the line.
struct LineInfo {
    // Unread copy of the requested name in both loaders. Cache lookup compares its own entry name.
    char name[64];      // offset 0x0
    // General tuning and exception ranges for this line. The driver starts with the defaults and looks up by travel.
    AIExceptions exc;   // offset 0x40
    // Lookahead: lineinfo.val "lookahead" min_t, max_t (the only keys shipped); min_dist 13, curv_dist 60, curv_t 0.
    LineParams params;  // offset 0x60
    // Both creation paths leave this null. The conditional free on the last cache release never runs.
    void* extra;        // offset 0x74
};

#endif
