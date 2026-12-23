#ifndef MSL_FLOAT_H
#define MSL_FLOAT_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

extern unsigned long __float_nan[];
extern unsigned long __float_huge[];
extern unsigned long __double_huge[];
extern unsigned long __float_max[];
extern unsigned long __float_epsilon[];

#ifdef __cplusplus
}
#endif

#define FLT_MAX (*(float*)__float_max)
#define FLT_EPSILON (*(float*)__float_epsilon)

#endif
