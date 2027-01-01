#ifndef MINILANG_ARRAY_H
#define MINILANG_ARRAY_H

#include "runtime-internal.h"

Value minilang_array_create(Runtime *rt, size_t length);
int minilang_array_resolve_index(Runtime *rt, Value array, Value position, size_t *index);
int minilang_array_get_length(Value value, int64_t *length);

#endif
