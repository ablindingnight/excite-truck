#ifndef MSL_EXTRAS_H
#define MSL_EXTRAS_H
#include <types.h>
#ifdef __cplusplus
extern "C" {
#endif

int stricmp(const char*, const char*);
int strcasecmp(const char*, const char*);
int strncasecmp(const char*, const char*, size_t);

#ifdef __cplusplus
}
#endif
#endif
