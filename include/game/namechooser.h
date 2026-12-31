#ifndef GAME_NAMECHOOSER_H
#define GAME_NAMECHOOSER_H

struct gArtSet;
// The on-screen keyboard that edits a name (keyboard.cpp; nameent runs it).
#include "game/common.h"
#include "game/menustate.h"

struct GTextFont;

// The name entry menu's keyboard control. It edits the caller's buffer and tracks
// the selected key and caps state.
class NameChooser : public UICustomControl {
public:
    NameChooser(char* buf, int max);
    virtual ~NameChooser(void);
    virtual void Enter(void);
    virtual void Exit(void);
    virtual void Changed(int key, void* value);
    virtual void Draw(void);
    virtual int Key(int key);
    virtual void Accept(void);     // 0x60
    virtual void Backspace(void);  // 0x64
    virtual void Caps(void);       // 0x68
    int IsDone(void);
    int Length(void);

    char* buf;    // offset 0x18: the name being edited, with a trailing '_' cursor while the keyboard is open
    int max;      // offset 0x1C: buffer size including the terminator (at most 11)
    GTextFont* font;  // offset 0x20: "uifnt_o.gtx", loaded in Enter
    gArtSet* box;    // offset 0x24: "namebox.img", the selector box loaded in Enter
    u8 done;      // offset 0x28: set when Done is accepted with a name entered
    bool caps;    // offset 0x29: upper case on (starts on); picks which letter of a two-letter key label is used
    int row;      // offset 0x2C: selected key row (0 to 4)
    int col;      // offset 0x30: selected key column in that row
    // Name entry clears this word after limiting input to 11 characters. No keyboard action reads it.
    int unk34;    // offset 0x34
};

#endif
