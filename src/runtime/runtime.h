#ifndef RUNTIME_H
#define RUNTIME_H

/**
 * 
 * 
 * 
 */
typedef enum
{
    V_NONE,                                      // 0
    V_INT,                                       // 1
    V_DOUBLE,                                    // 2
    V_BOOL,                                      // 3
    V_STRING,                                    // 4
    V_ARRAY,                                     // 5
    V_FUNCTION,                                  // 6
    V_STRUCT                                     // 7
} Kind;

/**
 * 
 * 
 * 
 */
typedef struct _String
{
    size_t refs;                                 // 0
    size_t length;                               // 8
    MINISTRDATA data;                            // 16
} String, *PString;                              // 24

/**
 * 
 * 
 * 
 */
typedef struct _Array
{
    size_t refs;                                 // 0
    size_t length;                               // 8
    MINIARRDATA data;                            // 16
} Array, *PArray;                                // 24

/**
 * 
 * 
 * 
 */
typedef struct _Function
{
    size_t refs;                                 // 0
    PCNode node;                                 // 8
} Function, *PFunction;                          // 16

typedef struct Structure Structure, *PStructure; // 32

/**
 * 
 * 
 * 
 */
typedef struct _Value
{
    Kind kind;                                   // 0
    union
    {
        MINIINT integer;
        MININUM number;
        MINIBOOL boolean;
        PString string;
        PArray array;
        PFunction function;
        PStructure structure;
    } as;                                        // 8
} Value, *PValue;                                // 16

/**
 * 
 * 
 * 
 */
struct Structure                                 // 32
{
    size_t refs;                                 // 0
    PCNode definition;                           // 8
    PValue fields;                               // 16
    size_t field_count;                          // 24
};

/**
 * 
 * 
 * 
 */
typedef struct _Variable
{
    PCSTR name;                                  // 0
    size_t length;                               // 8
    Value value;                                 // 16

    struct _Variable *next;                      // 32
} Variable, *PVariable;                          // 40

/**
 * 
 * 
 * 
 */
typedef struct _Environment
{
    PVariable variables;                         // 0
    PCNode class_context;                        // 8
} Environment, *PEnvironment;                    // 16

/**
 * 
 * 
 * 
 */
typedef struct _Runtime
{
    PFILE output;                                // 0
    PFILE errors;                                // 8
    MINIBOOL failed;                             // 12
    int first_output;                            // 16
    size_t depth;                                // 24
    size_t output_bytes;                         // 32
    size_t memory_used;                          // 40
    size_t memory_limit;                         // 48
    PCNode program;                              // 56
} Runtime, *PRuntime;                            // 64

/**
 * 
 * 
 * 
 */
typedef union
{
    max_align_t alignment;                       // 0
    size_t size;                                 // 8
} MemoryHeader;                                  // 16

#endif // RUNTIME_H