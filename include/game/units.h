#ifndef GAME_UNITS_H
#define GAME_UNITS_H

// Units the game's numbers were written in, converted to metres, kilograms, seconds, newtons and watts. The factors are
// the game's own (4/9 for mph, 0.305 for a foot). Macro names unproven.
#define Mph(x) (0.44444445f * (x))  // miles per hour to metres per second
#define Lb(x) (0.4545f * (x))  // pounds to kilograms
#define Ft(x) (0.305f * (x))  // feet to metres
#define In(x) (0.0254f * (x))  // inches to metres
#define Lbf(x) (4.45f * (x))  // pounds-force to newtons
#define FToK(x) (((x) - 32.0f) / 1.8f + 272.0f)  // degrees Fahrenheit to kelvins (the game adds 272, not 273)
#define Hp(x) (746.0f * (x))  // horsepower to watts

#endif
