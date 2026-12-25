#ifndef GAME_UNITS_H
#define GAME_UNITS_H

// Units the game's numbers were written in, converted to metres, kilograms, seconds, newtons and watts. The factors are
// the game's own (4/9 for mph, 0.305 for a foot). Macro names unproven.
#define kFoot 0.305f    // a foot in metres (the game's factor)
#define kInch 0.0254f   // an inch in metres
#define kPound 0.4545f  // a pound in kilograms (the game's factor)
#define Mph(x) (0.44444445f * (x))  // miles per hour to metres per second
#define Lb(x) (kPound * (x))  // pounds to kilograms
#define Ft(x) (kFoot * (x))  // feet to metres
#define In(x) (kInch * (x))  // inches to metres
#define Lbf(x) (4.45f * (x))  // pounds-force to newtons
#define FToK(x) (((x) - 32.0f) / 1.8f + 272.0f)  // degrees Fahrenheit to kelvins (the game adds 272, not 273)
#define Hp(x) (746.0f * (x))  // horsepower to watts

#endif
