#ifndef UTILS_H
#define UTILS_H
#include <stddef.h>

#endif // UTILS_H

void memory_error(void);
void *xmalloc(size_t size);
void *xrealloc(void *ptr, size_t size);