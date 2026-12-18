#ifndef GAME_MENUCUSTOMVIEW_H
#define GAME_MENUCUSTOMVIEW_H

// A custom view drawn inside a ModelWidget (uiapi item type 0x13). The whole class is header-inline: every unit that
// builds a derived view makes its own weak copy of the table and the empty defaults. The linker keeps the first, which
// is widgets'; the later units' tables (caruimod, achview) stay zero-filled.
// Class and slot names are unproven.
class MenuCustomView {
public:
    MenuCustomView(void) {}
    virtual ~MenuCustomView(void) {}
    virtual void Load(const char* name) = 0;                                  // 0x0C
    virtual void Reset(void) {}                                               // 0x10
    virtual void Update(int x, int y, int width, int height, float dt) = 0;   // 0x14
    virtual void PreDraw(void) {}
    virtual void Draw(void) = 0;                                              // 0x1C
    virtual int HandleKey(void) { return 0; }
    virtual void Close(void) {}
};

#endif
