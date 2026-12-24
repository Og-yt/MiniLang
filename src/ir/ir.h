#ifndef IR_H
#define IR_H

#include <stdint.h>

typedef struct
{
    // Unique identifier for an IR value
    uint32_t id;
} MlIRValueId;

typedef struct
{
    // Unique identifier for an IR instruction
    uint32_t id;
} MlIRInstructionId;

typedef struct
{
    // Unique identifier for an IR block
    uint32_t id;
} MlIRBlockId;

#endif // IR_H