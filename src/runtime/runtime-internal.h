#ifndef MINILANG_RUNTIME_INTERNAL_H
#define MINILANG_RUNTIME_INTERNAL_H

#include "minilang-internal.h"
#include "runtime.h"

void *runtime_allocate(Runtime *rt, size_t size);
void runtime_deallocate(Runtime *rt, void *pointer);
void runtime_fail(Runtime *rt, const char *format, ...);

#endif
