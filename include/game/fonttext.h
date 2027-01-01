#ifndef GAME_FONTTEXT_H
#define GAME_FONTTEXT_H
// Menu styles use this older text system for the width of X. The fonts that draw menu labels are separate.
struct Font;
typedef Font BitmapFont;

void DeleteFont(BitmapFont* f);
int GetFontTextWidth(BitmapFont* f, const char* text);
int CalculateFontStringWidth(BitmapFont* f, const char* text, int n);
int GetFontAscentHeight(BitmapFont* f);
int GetFontDescentHeight(BitmapFont* f);
int GetFontTotalHeight(BitmapFont* f);
void DrawTextWithFormatting(BitmapFont* f, unsigned short* pal, unsigned long flags, int x, int y, const char* fmt,
                            ...);
void FormatAndDrawText(BitmapFont* f, unsigned short* pal, unsigned long flags, int x, int y, const char* text, int n);

#endif
