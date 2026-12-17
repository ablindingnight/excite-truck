#ifndef GAME_FONTTEXT_H
#define GAME_FONTTEXT_H
// The existing bitmap producer owns the private global Font record and its C++ destructor.
// Keep that nominal type; GTextFont is the different glyph/outline record. No layout is exposed here.
struct Font;
typedef Font BitmapFont;

extern "C" {
void DeleteFont(BitmapFont* f);
int GetFontTextWidth(BitmapFont* f, const char* text);
int CalculateFontStringWidth(BitmapFont* f, const char* text, int n);
int GetFontAscentHeight(BitmapFont* f);
int GetFontDescentHeight(BitmapFont* f);
int GetFontTotalHeight(BitmapFont* f);
void DrawTextWithFormatting(BitmapFont* f, unsigned short* pal, unsigned long flags, int x, int y, const char* fmt,
                            ...);
void FormatAndDrawText(BitmapFont* f, unsigned short* pal, unsigned long flags, int x, int y, const char* text, int n);
}

#endif
