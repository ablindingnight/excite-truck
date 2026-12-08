#ifndef RVL_SDK_MTX_VECTYPE_H
#define RVL_SDK_MTX_VECTYPE_H
// Vec by itself: game/valvec3.h needs it without the rest of mtxtypes.h (several units have their own Vec2).
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct Vec {
    f32 x, y, z;
} Vec;

#ifdef __cplusplus
}
#endif
#endif
