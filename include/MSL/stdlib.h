#ifndef MSL_STDLIB_H
#define MSL_STDLIB_H
#include <stddef.h>
#include <internal/mbstring.h>
#include <internal/rand.h>
#include <internal/strtold.h>

#include <arith.h>

#ifdef __cplusplus
extern "C" {
#endif

int atoi(const char*);

void free(void* ptr);
void* malloc(size_t size);

typedef int (*_compare_function)(const void*, const void*);
void qsort(void* table_base, size_t num_members, size_t member_size,
           _compare_function compare_members);

#ifdef __cplusplus
}
#endif
#endif
