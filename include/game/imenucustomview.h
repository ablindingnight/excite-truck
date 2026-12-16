#ifndef GAME_IMENUCUSTOMVIEW_H
#define GAME_IMENUCUSTOMVIEW_H
#include "game/common.h"

class IMenuCustomView {
public:
    virtual ~IMenuCustomView(void) = 0;
    virtual void Load(const char* name) = 0;  // 0x0C
    virtual void Reset(void) = 0;             // 0x10
    virtual void Update(int x, int y, int w, int h, f32 dt) = 0;  // 0x14, menucustomview.h signature
    virtual void Unk18(void) = 0;
    virtual void Draw(void) = 0;              // 0x1C
    virtual int Unk20(void) = 0;
    virtual void Unk24(void) = 0;
};

inline IMenuCustomView::~IMenuCustomView(void) {}

#endif
