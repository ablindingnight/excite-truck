#ifndef GAME_GTEXT_H
#define GAME_GTEXT_H
// Shared raw font record and APIs from the native gtext producer. Glyph remains private.
struct Glyph;
struct GTextFont {
    long tex;
    unsigned char height,ascent,b6;
    GTextFont* outline;
    unsigned short count;
    Glyph* glyphs;
    unsigned long unk14;
    char* texName;
};
typedef char FontSize28[sizeof(GTextFont)==0x1C?1:-1];
extern "C" {
GTextFont* gTextGetFont(const char*);
void ReleaseGTextFont(GTextFont*);
void SetOutlineColor(unsigned long);
float CalculateTextWidth(GTextFont*,const char*,float);
int GetGTextFontHeight(GTextFont*);
int GetGTextFontAscent(GTextFont*);
void DrawColoredText(const char*,GTextFont*,float,float,unsigned long,int,float,float,float);
void DrawTextWithOutlineAndAlignment(const char*,GTextFont*,unsigned long,int,float,float,float,float);
void DrawTextScaled1(const char*,GTextFont*,unsigned long,int,float,float,float);
void PrintfGText(GTextFont*,unsigned long,int,const char*,float,float,float,...);
}
// gtext.cpp's functions, as it defines them.
#include "game/common.h"
#ifdef __cplusplus
extern "C" {
#endif

void SetDefaultOutlineColor(void);
void PrintFormattedText(GTextFont* font, u32 color, int align, const char* fmt, f32 x, f32 y, f32 z, f32 scale, f32 xs, ...);

#ifdef __cplusplus
}
#endif

#endif
