#ifndef UTIL_MUTF8_H
#define UTIL_MUTF8_H

#include <stddef.h>

size_t mutf8_encode(const char* in, char* out, size_t cap);

#endif
