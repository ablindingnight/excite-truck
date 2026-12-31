#ifndef GAME_MENUCUSTOMVIEW_H
#define GAME_MENUCUSTOMVIEW_H

// A custom view drawn inside a ModelWidget (uiapi item type 0x13). The whole class is header-inline: every unit that
// builds a derived view makes its own weak copy of the table and the empty defaults. The linker keeps the first, which
// is widgets'; the later units' tables (caruimod, achview) stay zero-filled.
class MenuCustomView {
public:
    // Constructs the view base without loading a model or choosing a camera.
    MenuCustomView(void) {}
    // Adds no cleanup after the supplied car or trophy view is destroyed. Shipped menus never use the owned preview.
    virtual ~MenuCustomView(void) {}
    virtual void Load(const char* name) = 0;                                  // 0x0C
    // Unused empty reset. The car and trophy views supplied by the shipped menus both override it.
    virtual void Reset(void) {}                                               // 0x10
    virtual void Update(int x, int y, int width, int height, float dt) = 0;   // 0x14
    // Does no preparation for the trophy preview. CarUIScreen overrides this hook before ModelWidget draws.
    virtual void PreDraw(void) {}
    virtual void Draw(void) = 0;                                              // 0x1C
    // Leaves trophy preview keys unhandled. ModelWidget drops the key code. CarUIScreen supplies its own override.
    virtual int HandleKey(void) { return 0; }
    // Unused close hook that leaves the model alone. Shipped menus supply car or trophy views with their own Close.
    virtual void Close(void) {}
};

#endif
