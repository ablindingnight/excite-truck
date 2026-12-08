#ifndef GAME_FONTTEXT_H
#define GAME_FONTTEXT_H
// The existing bitmap producer owns the private global Font record and its C++ destructor.
// Keep that nominal type; GTextFont is the different glyph/outline record. No layout is exposed here.
struct Font;
typedef Font BitmapFont;
extern "C" {
void DeleteFont(BitmapFont*);
int GetFontTextWidth(BitmapFont*,const char*);
int CalculateFontStringWidth(BitmapFont*,const char*,int);
int GetFontAscentHeight(BitmapFont*);
int GetFontDescentHeight(BitmapFont*);
int GetFontTotalHeight(BitmapFont*);
void DrawTextWithFormatting(BitmapFont*,unsigned long,unsigned long,int,int,const char*,...);
void FormatAndDrawText(BitmapFont*,unsigned long,unsigned long,int,int,const char*,int);
}
#endif
