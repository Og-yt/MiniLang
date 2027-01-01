#include "minilang-internal.h"
#include "string/minilang-string.h"

#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef enum
{
    V_NONE,
    V_INT,
    V_DOUBLE,
    V_BOOL,
    V_STRING,
    V_ARRAY,
    V_FUNCTION,
    V_STRUCT
} Kind;

typedef struct _String
{
    size_t refs;
    size_t length;
    MINISTRDATA data;
} String, *PString;

typedef struct _Array
{
    size_t refs;
    size_t length;
    MINIARRDATA data;
} Array, *PArray;

typedef struct _Function
{
    size_t refs;
    PCNode node;
} Function, *PFunction;

typedef struct Structure Structure, *PStructure;

typedef struct _Value
{
    Kind kind;
    union
    {
        MINIINT integer;
        MININUM number;
        MINIBOOL boolean;
        PString string;
        PArray array;
        PFunction function;
        PStructure structure;
    } as;
} Value, *PValue;

struct Structure
{
    size_t refs;
    PCNode definition;
    PValue fields;
    size_t field_count;
};

typedef struct _Variable
{
    PCSTR name;
    size_t length;
    Value value;

    struct _Variable *next;
} Variable, *PVariable;

typedef struct _Environment
{
    Variable *variables;
    PCNode class_context;
} Environment, *PEnvironment;

typedef struct _Runtime
{
    FILE *output;
    FILE *errors;
    int failed;
    int first_output;
    size_t depth;
    size_t output_bytes;
    size_t memory_used;
    size_t memory_limit;
    const Node *program;
} Runtime, *PRuntime;

typedef union
{
    max_align_t alignment;
    size_t size;
} MemoryHeader;

static void fail(Runtime *rt, const char *format, ...)
{
    if (rt->failed)
    {
        return;
    }

    rt->failed = 1;

    va_list arguments;
    va_start(arguments, format);
    vfprintf(rt->errors, format, arguments);
    va_end(arguments);

    fputc('\n', rt->errors);
}

static void *memory(Runtime *rt, size_t size)
{
    if (!size)
    {
        size = 1;
    }

    if (size > SIZE_MAX - sizeof(MemoryHeader) ||
        size + sizeof(MemoryHeader) > rt->memory_limit - rt->memory_used)
    {
        fail(rt, "Error: memory limit exceeded");
        return NULL;
    }

    size_t total = size + sizeof(MemoryHeader);
    MemoryHeader *result = malloc(total);
    if (!result)
    {
        fail(rt, "Error: out of memory");
        return NULL;
    }

    result->size = total;
    rt->memory_used += total;

    return result + 1;
}

static void release_memory(Runtime *rt, void *pointer)
{
    if (!pointer)
    {
        return;
    }

    MemoryHeader *header = (MemoryHeader *)pointer - 1;
    rt->memory_used -= header->size;

    free(header);
}

static int is_kind(const Node *node, const char *kind)
{
    return node && strcmp(node->kind, kind) == 0;
}

static int is_value(const Node *node, const char *value)
{
    size_t length = strlen(value);
    return node && node->value && node->value_length == length &&
           memcmp(node->value, value, length) == 0;
}

static Value none(void)
{
    return (Value){.kind = V_NONE};
}

static Value integer(int64_t value)
{
    return (Value){.kind = V_INT, .as.integer = value};
}

static Value boolean(int value)
{
    return (Value){.kind = V_BOOL, .as.boolean = !!value};
}

static Value retain(Value value)
{
    if (value.kind == V_STRING)
    {
        value.as.string->refs++;
    }
    else if (value.kind == V_ARRAY)
    {
        value.as.array->refs++;
    }
    else if (value.kind == V_FUNCTION)
    {
        value.as.function->refs++;
    }
    else if (value.kind == V_STRUCT)
    {
        value.as.structure->refs++;
    }

    return value;
}

static void release(Runtime *rt, Value value)
{
    if (value.kind == V_STRING && --value.as.string->refs == 0)
    {
        release_memory(rt, value.as.string->data);
        release_memory(rt, value.as.string);
    }
    else if (value.kind == V_ARRAY && --value.as.array->refs == 0)
    {
        release_memory(rt, value.as.array->data);
        release_memory(rt, value.as.array);
    }
    else if (value.kind == V_FUNCTION && --value.as.function->refs == 0)
    {
        release_memory(rt, value.as.function);
    }
    else if (value.kind == V_STRUCT && --value.as.structure->refs == 0)
    {
        for (size_t i = 0; i < value.as.structure->field_count; i++)
        {
            release(rt, value.as.structure->fields[i]);
        }

        release_memory(rt, value.as.structure->fields);
        release_memory(rt, value.as.structure);
    }
}

static Value allocate_string(Runtime *rt, size_t length)
{
    PString string = memory(rt, sizeof(*string));
    if (!string)
    {
        return none();
    }

    string->data = memory(rt, length);
    if (!string->data)
    {
        release_memory(rt, string);
        return none();
    }

    string->length = length;
    string->refs = 1;

    return (Value){.kind = V_STRING, .as.string = string};
}

static Value make_string(Runtime *rt, const char *data, size_t length)
{
    Value result = allocate_string(rt, length);
    if (result.kind == V_STRING && length)
    {
        memcpy(result.as.string->data, data, length);
    }

    return result;
}

static Value make_array(Runtime *rt, size_t length)
{
    if (length > SIZE_MAX / sizeof(int64_t))
    {
        fail(rt, "Error: out of memory");
        return none();
    }

    Array *array = memory(rt, sizeof(*array));
    if (!array)
    {
        return none();
    }

    array->data = memory(rt, length * sizeof(*array->data));
    if (!array->data)
    {
        release_memory(rt, array);
        return none();
    }

    array->length = length;
    array->refs = 1;

    return (Value){.kind = V_ARRAY, .as.array = array};
}

static const Node *struct_definition(Runtime *rt, const Node *type)
{
    if (!type || !type->value)
    {
        return NULL;
    }

    for (const Node *item = rt->program->first; item; item = item->next)
    {
        if ((is_kind(item, "typedef") || is_kind(item, "class")) &&
            item->value_length == type->value_length &&
            memcmp(item->value, type->value, type->value_length) == 0)
        {
            return item;
        }
    }

    return NULL;
}

static const Node *struct_fields(const Node *definition)
{
    return definition && definition->first ? definition->first->first : NULL;
}

static const Node *find_struct_field(const Node *definition, const Node *name, size_t *index)
{
    size_t current = 0;
    for (const Node *field = struct_fields(definition); field; field = field->next, current++)
    {
        if (field->value_length == name->value_length &&
            memcmp(field->value, name->value, name->value_length) == 0)
        {
            if (index)
            {
                *index = current;
            }

            return field;
        }
    }

    return NULL;
}

static int member_accessible(const Environment *env, const Node *definition, const Node *member)
{
    const Node *marker = member && member->first ? member->first->next : NULL;
    return !is_kind(marker, "private") || env->class_context == definition;
}

static const Node *find_class_method(const Node *definition, const Node *name)
{
    for (const Node *method = definition && definition->first ? definition->first->next : NULL;
         method; method = method->next)
    {
        if (is_kind(method, "method") && method->value_length == name->value_length &&
            memcmp(method->value, name->value, name->value_length) == 0)
        {
            return method;
        }
    }
    return NULL;
}

static Value clone_structure(Runtime *rt, Value value)
{
    if (is_kind(value.as.structure->definition, "class"))
    {
        return retain(value);
    }

    Structure *copy = memory(rt, sizeof(*copy));
    if (!copy)
    {
        return none();
    }

    copy->field_count = value.as.structure->field_count;
    copy->definition = value.as.structure->definition;

    copy->refs = 1;
    if (copy->field_count > SIZE_MAX / sizeof(*copy->fields))
    {
        release_memory(rt, copy);
        fail(rt, "Error: out of memory");

        return none();
    }

    copy->fields = memory(rt, copy->field_count * sizeof(*copy->fields));
    if (!copy->fields)
    {
        release_memory(rt, copy);
        return none();
    }

    for (size_t i = 0; i < copy->field_count; i++)
    {
        copy->fields[i] = retain(value.as.structure->fields[i]);
    }

    return (Value){.kind = V_STRUCT, .as.structure = copy};
}

static int field_type_matches(const Node *field, Value value)
{
    const Node *type = field ? field->first : NULL;
    return (is_value(type, "int") && value.kind == V_INT) ||
           (is_value(type, "double") && value.kind == V_DOUBLE) ||
           (is_value(type, "string") && value.kind == V_STRING) ||
           (is_value(type, "bool") && value.kind == V_BOOL);
}

static Value default_field_value(Runtime *rt, const Node *field)
{
    const Node *type = field ? field->first : NULL;
    if (is_value(type, "int"))
    {
        return integer(0);
    }
    if (is_value(type, "double"))
    {
        return (Value){.kind = V_DOUBLE, .as.number = 0.0};
    }
    if (is_value(type, "bool"))
    {
        return boolean(0);
    }
    if (is_value(type, "string"))
    {
        return make_string(rt, "", 0);
    }

    fail(rt, "Compile error: unsupported type '%.*s' for class field '%.*s'",
         type ? (int)type->value_length : 0,
         type && type->value ? type->value : "",
         field ? (int)field->value_length : 0,
         field && field->value ? field->value : "");
    return none();
}

static Variable *lookup(Environment *env, const Node *name)
{
    for (Variable *item = env->variables; item; item = item->next)
    {
        if (item->length == name->value_length &&
            memcmp(item->name, name->value, item->length) == 0)
        {
            return item;
        }
    }

    return NULL;
}

static void bind(Runtime *rt, Environment *env, const Node *name, Value value)
{
    Variable *item = memory(rt, sizeof(*item));
    if (!item)
    {
        fail(rt, "Error: out of memory");
        return;
    }

    *item = (Variable){.name = name->value, .length = name->value_length, .value = retain(value), .next = env->variables};
    env->variables = item;
}

static void clear_environment(Runtime *rt, Environment *env)
{
    while (env->variables)
    {
        Variable *item = env->variables;
        env->variables = item->next;

        release(rt, item->value);
        release_memory(rt, item);
    }
}

static int enter(Runtime *rt)
{
    if (rt->failed)
    {
        return 0;
    }

    if (rt->depth >= 256)
    {
        fail(rt, "Runtime error: execution nesting is too deep");
        return 0;
    }

    rt->depth++;
    return 1;
}

static Value evaluate(Runtime *rt, Environment *env, const Node *node);
static int statements(Runtime *rt, Environment *env, const Node *first, Value *returned);

static Value read_integer(Runtime *rt, const Node *node, int negative)
{
    const char *text = node->value;
    size_t length = node->value_length;
    while (length > 1 && *text == '0')
    {
        text++;
        length--;
    }

    const char *limit = negative ? "9223372036854775808" : "9223372036854775807";
    if (length > 19 || (length == 19 && memcmp(text, limit, 19) > 0))
    {
        fail(rt, "Runtime error: integer overflow");
        return none();
    }

    uint64_t value = 0;
    for (size_t i = 0; i < length; i++)
    {
        value = value * 10 + (unsigned)(text[i] - '0');
    }

    if (negative && value == UINT64_C(9223372036854775808))
    {
        return integer(INT64_MIN);
    }

    return integer(negative ? -(int64_t)value : (int64_t)value);
}

static Value read_double(Runtime *rt, const Node *node)
{
    if (node->value_length == SIZE_MAX)
    {
        fail(rt, "Error: out of memory");
        return none();
    }

    char *text = memory(rt, node->value_length + 1);
    if (!text)
    {
        return none();
    }

    memcpy(text, node->value, node->value_length);
    text[node->value_length] = '\0';

    double value = strtod(text, NULL);
    release_memory(rt, text);
    if (!isfinite(value))
    {
        fail(rt, "Syntax error: could not parse the program");
        return none();
    }

    return (Value){.kind = V_DOUBLE, .as.number = value};
}

static int index_value(Runtime *rt, Value array, Value position, size_t *index)
{
    if (array.kind != V_ARRAY)
    {
        fail(rt, "Runtime error: only arrays can be indexed");
    }
    else if (position.kind != V_INT)
    {
        fail(rt, "Runtime error: array index must be an integer");
    }
    else if (position.as.integer < 0 || (uint64_t)position.as.integer >= array.as.array->length)
    {
        fail(rt, "Runtime error: array index %" PRId64 " is out of range (length %zu)",
             position.as.integer, array.as.array->length);
    }
    else
    {
        *index = (size_t)position.as.integer;
        return 1;
    }

    return 0;
}

static int same_value(Value a, Value b)
{
    if (a.kind != b.kind)
    {
        return 0;
    }

    switch (a.kind)
    {
    case V_INT:
        return a.as.integer == b.as.integer;
    case V_DOUBLE:
        return a.as.number == b.as.number;
    case V_BOOL:
        return a.as.boolean == b.as.boolean;
    case V_STRING:
        return a.as.string->length == b.as.string->length &&
               memcmp(a.as.string->data, b.as.string->data, a.as.string->length) == 0;
    case V_ARRAY:
        return a.as.array->length == b.as.array->length &&
               memcmp(a.as.array->data, b.as.array->data, a.as.array->length * sizeof(int64_t)) == 0;
    case V_FUNCTION:
        return a.as.function == b.as.function;
    case V_STRUCT:
        return a.as.structure == b.as.structure;
    default:
        return 0;
    }
}

static Value binary(Runtime *rt, const Node *node, Value a, Value b)
{
    if (is_value(node, "Equal") || is_value(node, "NotEqual"))
    {
        return boolean(same_value(a, b) != is_value(node, "NotEqual"));
    }

    if (a.kind == V_INT && b.kind == V_INT)
    {
        int64_t result = 0;
        if (is_value(node, "Add"))
        {
            if (__builtin_add_overflow(a.as.integer, b.as.integer, &result))
            {
                fail(rt, "Runtime error: integer overflow");
            }
            else
            {
                return integer(result);
            }
        }
        else if (is_value(node, "Subtract"))
        {
            if (__builtin_sub_overflow(a.as.integer, b.as.integer, &result))
            {
                fail(rt, "Runtime error: integer overflow");
            }
            else
            {
                return integer(result);
            }
        }
        else if (is_value(node, "Multiply"))
        {
            if (__builtin_mul_overflow(a.as.integer, b.as.integer, &result))
            {
                fail(rt, "Runtime error: integer overflow");
            }
            else
            {
                return integer(result);
            }
        }
        else if (is_value(node, "Divide"))
        {
            if (!b.as.integer)
            {
                fail(rt, "Runtime error: division by zero");
            }
            else if (a.as.integer == INT64_MIN && b.as.integer == -1)
            {
                fail(rt, "Runtime error: integer overflow");
            }
            else
            {
                return integer(a.as.integer / b.as.integer);
            }
        }
        else if (is_value(node, "Less"))
        {
            return boolean(a.as.integer < b.as.integer);
        }
        else if (is_value(node, "LessEqual"))
        {
            return boolean(a.as.integer <= b.as.integer);
        }
        else if (is_value(node, "Greater"))
        {
            return boolean(a.as.integer > b.as.integer);
        }
        else if (is_value(node, "GreaterEqual"))
        {
            return boolean(a.as.integer >= b.as.integer);
        }
    }
    else if (a.kind == V_DOUBLE && b.kind == V_DOUBLE)
    {
        double x = a.as.number, y = b.as.number;
        if (is_value(node, "Add"))
        {
            return (Value){.kind = V_DOUBLE, .as.number = x + y};
        }

        if (is_value(node, "Subtract"))
        {
            return (Value){.kind = V_DOUBLE, .as.number = x - y};
        }

        if (is_value(node, "Multiply"))
        {
            return (Value){.kind = V_DOUBLE, .as.number = x * y};
        }

        if (is_value(node, "Divide"))
        {
            if (y == 0)
            {
                fail(rt, "Runtime error: division by zero");
            }
            else
            {
                return (Value){.kind = V_DOUBLE, .as.number = x / y};
            }
        }

        if (is_value(node, "Less"))
        {
            return boolean(x < y);
        }

        if (is_value(node, "LessEqual"))
        {
            return boolean(x <= y);
        }

        if (is_value(node, "Greater"))
        {
            return boolean(x > y);
        }

        if (is_value(node, "GreaterEqual"))
        {
            return boolean(x >= y);
        }
    }
    else if (a.kind == V_BOOL && b.kind == V_BOOL)
    {
        if (is_value(node, "And"))
        {
            return boolean(a.as.boolean && b.as.boolean);
        }

        if (is_value(node, "Or"))
        {
            return boolean(a.as.boolean || b.as.boolean);
        }
    }

    if (!rt->failed)
    {
        fail(rt, "Runtime error: invalid operands for %.*s", (int)node->value_length, node->value);
    }

    return none();
}

static MINILANG_STRING string_view(const PString string)
{
    return (MINILANG_STRING){.data = string->data, .length = string->length};
}

static Value invoke_function(Runtime *rt, Environment *env, const Node *call,
                             const Node *function, const Node *arguments,
                             Value receiver, const Node *class_context)
{
    const Node *parameters = function->first;
    const Node *return_type = parameters->next;
    const Node *body = return_type->next;
    size_t expected = 0, actual = 0;

    for (const Node *p = parameters->first; p; p = p->next)
    {
        expected++;
    }

    for (const Node *p = arguments; p; p = p->next)
    {
        actual++;
    }

    if (expected != actual)
    {
        fail(rt, "Runtime error: function '%.*s' expects %zu arguments", (int)call->value_length, call->value, expected);
        return none();
    }

    Environment local = {.class_context = class_context};
    const Node *parameter = parameters->first;
    const Node *argument = arguments;
    if (expected > SIZE_MAX / sizeof(Value))
    {
        fail(rt, "Error: out of memory");
        return none();
    }

    Value *values = memory(rt, expected * sizeof(*values));
    if (!values)
    {
        return none();
    }

    size_t evaluated = 0;
    while (argument && !rt->failed)
    {
        values[evaluated++] = evaluate(rt, env, argument);
        argument = argument->next;
    }

    size_t index = 0;
    while (parameter && !rt->failed)
    {
        Value value = values[index++];
        const Node *type = parameter->first;
        if (!rt->failed &&
            !((is_value(type, "int") && value.kind == V_INT) ||
              (is_value(type, "double") && value.kind == V_DOUBLE) ||
              (is_value(type, "string") && value.kind == V_STRING)))
        {
            fail(rt, "Runtime error: argument '%.*s' must be %.*s",
                 (int)parameter->value_length, parameter->value,
                 (int)type->value_length, type->value);
        }

        if (!rt->failed)
        {
            bind(rt, &local, parameter, value);
        }

        parameter = parameter->next;
    }

    for (size_t i = 0; i < evaluated; i++)
    {
        release(rt, values[i]);
    }

    release_memory(rt, values);

    if (!rt->failed && class_context)
    {
        const Node this_name = {.value = "this", .value_length = 4};
        bind(rt, &local, &this_name, receiver);
    }

    Value result = none();
    int returned = rt->failed ? 0 : statements(rt, &local, body->first, &result);

    clear_environment(rt, &local);
    if (!rt->failed && !returned)
    {
        fail(rt, "Runtime error: function '%.*s' did not return a value", (int)call->value_length, call->value);
    }

    if (!rt->failed &&
        !((is_value(return_type, "int") && result.kind == V_INT) ||
          (is_value(return_type, "double") && result.kind == V_DOUBLE) ||
          (is_value(return_type, "string") && result.kind == V_STRING)))
    {
        fail(rt, "Runtime error: function '%.*s' must return %.*s",
             (int)call->value_length, call->value, (int)return_type->value_length, return_type->value);
    }

    if (rt->failed)
    {
        release(rt, result);
        return none();
    }

    return result;
}

static Value call_function(Runtime *rt, Environment *env, const Node *call)
{
    Variable *variable = lookup(env, call);
    if (!variable)
    {
        fail(rt, "Runtime error: undefined variable '%.*s'", (int)call->value_length, call->value);
        return none();
    }

    if (variable->value.kind != V_FUNCTION)
    {
        fail(rt, "Runtime error: '%.*s' is not a function", (int)call->value_length, call->value);
        return none();
    }

    return invoke_function(rt, env, call, variable->value.as.function->node,
                           call->first, none(), NULL);
}

static size_t utf8_width(unsigned char c)
{
    if (c < 0x80)
    {
        return 1;
    }

    if (c < 0xe0)
    {
        return 2;
    }

    if (c < 0xf0)
    {
        return 3;
    }

    return 4;
}

static uint32_t utf8_codepoint(const unsigned char *text, size_t width)
{
    uint32_t value = width == 1 ? text[0] : text[0] & (0x7fu >> width);
    for (size_t i = 1; i < width; i++)
    {
        value = (value << 6) | (text[i] & 0x3f);
    }

    return value;
}

static Value builtin(Runtime *rt, Environment *env, const Node *node)
{
    if (!node->first)
    {
        fail(rt, "Error: invalid runtime AST");
        return none();
    }

    Value a = evaluate(rt, env, node->first);
    Value b = none();
    if (node->first->next && !rt->failed)
    {
        b = evaluate(rt, env, node->first->next);
    }

    Value result = none();
    if (rt->failed)
    {
        goto done;
    }

    if (is_kind(node, "length"))
    {
        if (a.kind != V_ARRAY)
        {
            fail(rt, "Runtime error: len expects an array");
        }
        else
        {
            result = integer((int64_t)a.as.array->length);
        }
    }
    else if (is_kind(node, "stringLength"))
    {
        if (a.kind != V_STRING)
        {
            fail(rt, "Runtime error: strlen expects a string");
        }
        else
        {
            MINILANG_STRING view = string_view(a.as.string);
            result = integer((int64_t)minilang_string_length(&view));
        }
    }
    else if (is_kind(node, "stringCompare"))
    {
        if (a.kind != V_STRING || b.kind != V_STRING)
        {
            fail(rt, "Runtime error: strcmp expects two strings");
        }
        else
        {
            MINILANG_STRING left = string_view(a.as.string);
            MINILANG_STRING right = string_view(b.as.string);

            result = integer(minilang_string_compare(&left, &right));
        }
    }
    else if (is_kind(node, "stringConcat"))
    {
        if (a.kind != V_STRING || b.kind != V_STRING)
        {
            fail(rt, "Runtime error: strcat expects two strings");
        }
        else if (a.as.string->length > SIZE_MAX - b.as.string->length)
        {
            fail(rt, "Error: out of memory");
        }
        else
        {
            size_t length = a.as.string->length + b.as.string->length;
            result = allocate_string(rt, length);
            if (result.kind == V_STRING)
            {
                memcpy(result.as.string->data, a.as.string->data, a.as.string->length);
                memcpy(result.as.string->data + a.as.string->length, b.as.string->data, b.as.string->length);
            }
        }
    }
    else if (is_kind(node, "stringReverse"))
    {
        if (a.kind != V_STRING)
        {
            fail(rt, "Runtime error: strrev expects a string");
        }
        else
        {
            size_t length = a.as.string->length, end = length, target = 0;
            result = allocate_string(rt, length);
            if (result.kind == V_STRING)
            {
                while (end)
                {
                    size_t start = end - 1;
                    while (start && ((unsigned char)a.as.string->data[start] & 0xc0) == 0x80)
                    {
                        start--;
                    }

                    memcpy(result.as.string->data + target, a.as.string->data + start, end - start);

                    target += end - start;
                    end = start;
                }
            }
        }
    }
    else if (is_kind(node, "stringReverseCharacter"))
    {
        if (a.kind != V_STRING || b.kind != V_INT)
        {
            fail(rt, "Runtime error: strrchr expects a string and an integer");
        }
        else if (b.as.integer < 0 || b.as.integer > 0x10ffff ||
                 (b.as.integer >= 0xd800 && b.as.integer <= 0xdfff))
        {
            fail(rt, "Runtime error: strrchr expects a valid Unicode code point");
        }
        else
        {
            MINILANG_STRING view = string_view(a.as.string);

            size_t length = minilang_string_length(&view);
            int64_t last = b.as.integer == 0 ? (int64_t)length : -1;
            for (size_t i = 0; i < length;)
            {
                size_t width = utf8_width((unsigned char)a.as.string->data[i]);
                if (utf8_codepoint((const unsigned char *)a.as.string->data + i, width) == (uint32_t)b.as.integer)
                {
                    last = (int64_t)i;
                }

                i += width;
            }

            result = integer(last);
        }
    }

done:
    release(rt, a);
    release(rt, b);

    return result;
}

static Value evaluate_inner(Runtime *rt, Environment *env, const Node *node)
{
    if (is_kind(node, "integer"))
    {
        return read_integer(rt, node, 0);
    }

    if (is_kind(node, "double"))
    {
        return read_double(rt, node);
    }

    if (is_kind(node, "string"))
    {
        return make_string(rt, node->value, node->value_length);
    }

    if (is_kind(node, "boolean"))
    {
        return boolean(is_value(node, "true"));
    }

    if (is_kind(node, "variable"))
    {
        Variable *variable = lookup(env, node);
        if (!variable)
        {
            fail(rt, "Runtime error: undefined variable '%.*s'", (int)node->value_length, node->value);
            return none();
        }

        return retain(variable->value);
    }

    if (is_kind(node, "function"))
    {
        Function *function = memory(rt, sizeof(*function));
        if (!function)
        {
            return none();
        }

        *function = (Function){.refs = 1, .node = node};
        return (Value){.kind = V_FUNCTION, .as.function = function};
    }

    if (is_kind(node, "call"))
    {
        return call_function(rt, env, node);
    }

    if (is_kind(node, "methodCall"))
    {
        Value receiver = evaluate(rt, env, node->first);
        Value result = none();
        if (!rt->failed && (receiver.kind != V_STRUCT ||
                            !is_kind(receiver.as.structure->definition, "class")))
        {
            fail(rt, "Runtime error: method call requires a class instance");
        }
        else if (!rt->failed)
        {
            const Node *definition = receiver.as.structure->definition;
            const Node *method = find_class_method(definition, node);

            if (!method)
            {
                fail(rt, "Runtime error: class has no method '%.*s'",
                     (int)node->value_length, node->value);
            }
            else if (!member_accessible(env, definition, method))
            {
                fail(rt, "Runtime error: method '%.*s' is private",
                     (int)node->value_length, node->value);
            }
            else
            {
                result = invoke_function(rt, env, node, method->first, node->first->next,
                                         receiver, definition);
            }
        }

        release(rt, receiver);
        return result;
    }

    if (is_kind(node, "index"))
    {
        Value a = evaluate(rt, env, node->first);
        Value b = rt->failed ? none() : evaluate(rt, env, node->first->next);

        size_t index = 0;
        Value result = !rt->failed && index_value(rt, a, b, &index) ? integer(a.as.array->data[index]) : none();

        release(rt, a);
        release(rt, b);

        return result;
    }

    if (is_kind(node, "member"))
    {
        Value base = evaluate(rt, env, node->first);
        Value result = none();
        if (!rt->failed && base.kind != V_STRUCT)
        {
            fail(rt, "Runtime error: member access requires a struct");
        }
        else if (!rt->failed)
        {
            size_t index = 0;
            const Node *field = find_struct_field(base.as.structure->definition, node, &index);
            if (!field)
            {
                fail(rt, "Runtime error: struct has no field '%.*s'",
                     (int)node->value_length, node->value);
            }
            else if (!member_accessible(env, base.as.structure->definition, field))
            {
                fail(rt, "Runtime error: field '%.*s' is private",
                     (int)node->value_length, node->value);
            }
            else
            {
                result = retain(base.as.structure->fields[index]);
            }
        }

        release(rt, base);
        return result;
    }

    if (is_kind(node, "length") || is_kind(node, "stringLength") ||
        is_kind(node, "stringCompare") || is_kind(node, "stringConcat") ||
        is_kind(node, "stringReverse") || is_kind(node, "stringReverseCharacter"))
    {
        return builtin(rt, env, node);
    }

    if (is_kind(node, "unary"))
    {
        if (is_value(node, "Negate") && is_kind(node->first, "integer"))
        {
            return read_integer(rt, node->first, 1);
        }

        if (is_value(node, "PreIncrement") || is_value(node, "PreDecrement") ||
            is_value(node, "PostIncrement") || is_value(node, "PostDecrement"))
        {
            const int increment = is_value(node, "PreIncrement") || is_value(node, "PostIncrement");
            const int postfix = is_value(node, "PostIncrement") || is_value(node, "PostDecrement");

            const Node *operand = node->first;
            if (is_kind(operand, "variable"))
            {
                Variable *variable = lookup(env, operand);
                if (!variable)
                {
                    fail(rt, "Runtime error: undefined variable '%.*s'", (int)operand->value_length, operand->value);
                    return none();
                }

                if (variable->value.kind != V_INT)
                {
                    fail(rt, "Runtime error: ++ and -- require an integer variable");
                    return none();
                }

                int64_t old = variable->value.as.integer;
                int64_t updated;
                if ((increment && __builtin_add_overflow(old, 1, &updated)) ||
                    (!increment && __builtin_sub_overflow(old, 1, &updated)))
                {
                    fail(rt, "Runtime error: integer overflow");
                    return none();
                }

                if (postfix)
                {
                    release(rt, variable->value);
                    variable->value = integer(updated);

                    return integer(old);
                }

                release(rt, variable->value);
                variable->value = integer(updated);

                return integer(updated);
            }

            if (is_kind(operand, "index"))
            {
                Value array_value = evaluate(rt, env, operand->first);
                Value position = rt->failed ? none() : evaluate(rt, env, operand->first->next);

                size_t index = 0;
                if (!rt->failed && array_value.kind == V_ARRAY &&
                    position.kind == V_INT && index_value(rt, array_value, position, &index))
                {
                    int64_t old = array_value.as.array->data[index];
                    int64_t updated;
                    if ((increment && __builtin_add_overflow(old, 1, &updated)) ||
                        (!increment && __builtin_sub_overflow(old, 1, &updated)))
                    {
                        fail(rt, "Runtime error: integer overflow");
                    }
                    else
                    {
                        Variable *variable = lookup(env, operand->first);
                        if (!variable)
                        {
                            fail(rt, "Runtime error: assignment to undefined variable '%.*s'",
                                 (int)operand->first->value_length, operand->first->value);
                        }
                        else
                        {
                            Value array = make_array(rt, array_value.as.array->length);
                            if (!rt->failed)
                            {
                                memcpy(array.as.array->data, array_value.as.array->data,
                                       array_value.as.array->length * sizeof(int64_t));

                                array.as.array->data[index] = updated;
                                release(rt, variable->value);
                                variable->value = array;

                                release(rt, position);
                                release(rt, array_value);

                                return postfix ? integer(old) : integer(updated);
                            }
                        }
                    }
                }
                else if (!rt->failed)
                {
                    fail(rt, "Runtime error: ++ and -- require an integer array element");
                }

                release(rt, position);
                release(rt, array_value);

                return none();
            }

            fail(rt, "Runtime error: ++ and -- require a variable or array element");
            return none();
        }

        Value value = evaluate(rt, env, node->first);
        if (rt->failed)
        {
            return value;
        }

        Value result = none();
        if (is_value(node, "Negate") && value.kind == V_INT)
        {
            if (value.as.integer == INT64_MIN)
            {
                fail(rt, "Runtime error: integer overflow");
            }
            else
            {
                result = integer(-value.as.integer);
            }
        }
        else if (is_value(node, "Negate") && value.kind == V_DOUBLE)
        {
            result = (Value){.kind = V_DOUBLE, .as.number = -value.as.number};
        }
        else if (is_value(node, "Not") && value.kind == V_BOOL)
        {
            result = boolean(!value.as.boolean);
        }
        else
        {
            fail(rt, "Runtime error: invalid operand for %.*s", (int)node->value_length, node->value);
        }

        release(rt, value);
        return result;
    }

    if (is_kind(node, "binary"))
    {
        Value left = evaluate(rt, env, node->first);
        Value right = rt->failed ? none() : evaluate(rt, env, node->first->next);
        Value result = rt->failed ? none() : binary(rt, node, left, right);

        release(rt, left);
        release(rt, right);

        return result;
    }

    fail(rt, "Error: unsupported expression '%s'", node->kind);
    return none();
}

static Value evaluate(Runtime *rt, Environment *env, const Node *node)
{
    if (!node)
    {
        fail(rt, "Error: invalid runtime AST");
        return none();
    }

    if (!enter(rt))
    {
        return none();
    }

    Value result = evaluate_inner(rt, env, node);
    rt->depth--;

    return result;
}

static void json_string(FILE *output, const char *text, size_t length)
{
    fputc('"', output);
    for (size_t i = 0; i < length; i++)
    {
        unsigned char c = (unsigned char)text[i];
        if (c == '"' || c == '\\')
        {
            fputc('\\', output);
            fputc(c, output);
        }
        else if (c < 0x20)
        {
            fprintf(output, "\\u%04x", (unsigned)c);
        }
        else
        {
            fputc(c, output);
        }
    }

    fputc('"', output);
}

static size_t formatted_value_size(Value value)
{
    size_t size = 0;
    if (value.kind == V_INT)
    {
        return (size_t)snprintf(NULL, 0, "%" PRId64, value.as.integer);
    }

    if (value.kind == V_DOUBLE)
    {
        return (size_t)snprintf(NULL, 0, "%.17g", value.as.number);
    }

    if (value.kind == V_BOOL)
    {
        return value.as.boolean ? 4 : 5;
    }

    if (value.kind == V_STRING)
    {
        return value.as.string->length;
    }

    if (value.kind == V_ARRAY)
    {
        size = 2;
        for (size_t i = 0; i < value.as.array->length; i++)
        {
            size_t item_size = (size_t)snprintf(NULL, 0, "%" PRId64, value.as.array->data[i]);
            if (item_size > SIZE_MAX - size - (i ? 1u : 0u))
            {
                return SIZE_MAX;
            }

            size += item_size + (i ? 1u : 0u);
        }

        return size;
    }

    if (value.kind == V_STRUCT)
    {
        const Node *definition = value.as.structure->definition;
        size = definition->value_length + 5;

        const Node *field = struct_fields(definition);
        size_t visible = 0;

        for (size_t i = 0; i < value.as.structure->field_count; i++, field = field->next)
        {
            if (is_kind(field->first ? field->first->next : NULL, "private"))
            {
                continue;
            }

            size_t item_size = formatted_value_size(value.as.structure->fields[i]);
            size_t extra = field->value_length + item_size + (visible ? 2u : 0u) + 2u;
            if (item_size == SIZE_MAX || extra > SIZE_MAX - size)
            {
                return SIZE_MAX;
            }

            size += extra;
            visible++;
        }

        return size;
    }

    return 0;
}

static void write_value_json(FILE *output, Value value)
{
    switch (value.kind)
    {
    case V_INT:
        fprintf(output, "[\"int\",\"%" PRId64 "\"]", value.as.integer);
        break;
    case V_DOUBLE:
        fputs("[\"double\",\"", output);
        if (isnan(value.as.number))
        {
            fputs("NaN", output);
        }
        else if (isinf(value.as.number))
        {
            fputs(signbit(value.as.number) ? "-Infinity" : "Infinity", output);
        }
        else
        {
            fprintf(output, "%.17g", value.as.number);
        }

        fputs("\"]", output);
        break;
    case V_BOOL:
        fprintf(output, "[\"bool\",%s]", value.as.boolean ? "true" : "false");
        break;
    case V_STRING:
        fputs("[\"string\",", output);
        json_string(output, value.as.string->data, value.as.string->length);
        fputc(']', output);

        break;
    case V_ARRAY:
        fputs("[\"array\",[", output);
        for (size_t i = 0; i < value.as.array->length; i++)
        {
            if (i)
            {
                fputc(',', output);
            }

            fprintf(output, "\"%" PRId64 "\"", value.as.array->data[i]);
        }

        fputs("]]", output);
        break;
    case V_STRUCT:
    {
        const Node *definition = value.as.structure->definition;
        const Node *field = struct_fields(definition);

        fputs("[\"struct\",[", output);
        json_string(output, definition->value, definition->value_length);
        fputs(",[", output);

        size_t visible = 0;
        for (size_t i = 0; i < value.as.structure->field_count; i++, field = field->next)
        {
            if (is_kind(field->first ? field->first->next : NULL, "private"))
            {
                continue;
            }

            if (visible++)
            {
                fputc(',', output);
            }

            fputc('[', output);
            json_string(output, field->value, field->value_length);
            fputc(',', output);
            write_value_json(output, value.as.structure->fields[i]);
            fputc(']', output);
        }

        fputs("]]]", output);
        break;
    }
    default:
        fputs("null", output);
        break;
    }
}

static void print_value(Runtime *rt, Value value)
{
    if (value.kind == V_FUNCTION)
    {
        fail(rt, "Runtime error: cannot print a function");
        return;
    }

    size_t length = 1;
    if (value.kind == V_INT)
    {
        length += (size_t)snprintf(NULL, 0, "%" PRId64, value.as.integer);
    }
    else if (value.kind == V_DOUBLE)
    {
        length += 1;
    }
    else if (value.kind == V_BOOL)
    {
        length += value.as.boolean ? 4 : 5;
    }
    else if (value.kind == V_STRING)
    {
        if (value.as.string->length > 1024u * 1024u - 1)
        {
            fail(rt, "Runtime error: output exceeds 1 MiB limit");
            return;
        }

        length += value.as.string->length;
    }
    else if (value.kind == V_ARRAY)
    {
        length += 2;
        for (size_t i = 0; i < value.as.array->length; i++)
        {
            length += (i ? 1 : 0) + (size_t)snprintf(NULL, 0, "%" PRId64, value.as.array->data[i]);
            if (length > 1024u * 1024u)
            {
                break;
            }
        }
    }
    else if (value.kind == V_STRUCT)
    {
        size_t formatted_size = formatted_value_size(value);
        if (formatted_size == SIZE_MAX)
        {
            fail(rt, "Runtime error: output exceeds 1 MiB limit");
            return;
        }

        length = formatted_size + 1;
    }
    if (length > 1024u * 1024u - rt->output_bytes)
    {
        fail(rt, "Runtime error: output exceeds 1 MiB limit");
        return;
    }

    rt->output_bytes += length;
    if (!rt->first_output)
    {
        fputc(',', rt->output);
    }

    rt->first_output = 0;
    if (value.kind == V_NONE)
    {
        fail(rt, "Error: invalid output value");
    }
    else
    {
        write_value_json(rt->output, value);
    }

    if (ferror(rt->output))
    {
        fail(rt, "Error: could not write output");
    }
}

static int condition(Runtime *rt, Environment *env, const Node *node)
{
    Value value = evaluate(rt, env, node);
    int result = 0;
    if (!rt->failed && value.kind != V_BOOL)
    {
        fail(rt, "Runtime error: expected a Boolean condition");
    }
    else if (!rt->failed)
    {
        result = value.as.boolean;
    }

    release(rt, value);
    return result;
}

static void array_declare(Runtime *rt, Environment *env, const Node *node)
{
    size_t count = 0;
    for (const Node *child = node->first; child; child = child->next)
    {
        count++;
    }

    if (count > SIZE_MAX / sizeof(Value))
    {
        fail(rt, "Error: out of memory");
        return;
    }

    Value *values = memory(rt, count * sizeof(*values));
    if (!values)
    {
        return;
    }

    size_t evaluated = 0;
    for (const Node *child = node->first; child && !rt->failed; child = child->next)
    {
        values[evaluated++] = evaluate(rt, env, child);
    }

    Value array = none();
    if (!rt->failed)
    {
        for (size_t i = 0; i < count; i++)
        {
            if (values[i].kind != V_INT)
            {
                fail(rt, "Runtime error: Array<int> elements must be integers");
                break;
            }
        }
    }

    if (!rt->failed && lookup(env, node))
    {
        fail(rt, "Runtime error: variable '%.*s' is already declared", (int)node->value_length, node->value);
    }

    if (!rt->failed)
    {
        array = make_array(rt, count);
        if (!rt->failed)
        {
            for (size_t i = 0; i < count; i++)
            {
                array.as.array->data[i] = values[i].as.integer;
            }

            bind(rt, env, node, array);
        }
    }

    release(rt, array);
    for (size_t i = 0; i < evaluated; i++)
    {
        release(rt, values[i]);
    }

    release_memory(rt, values);
}

static void struct_declare(Runtime *rt, Environment *env, const Node *node)
{
    const Node *type = node->first;
    const Node *initializer = type ? type->next : NULL;
    const Node *definition = struct_definition(rt, type);

    if (!definition)
    {
        fail(rt, "Compile error: unknown struct type '%.*s'",
             type ? (int)type->value_length : 0, type && type->value ? type->value : "");
        return;
    }

    if (is_kind(definition, "class"))
    {
        if (is_kind(initializer, "call") &&
            initializer->value_length == type->value_length &&
            memcmp(initializer->value, type->value, type->value_length) == 0)
        {
            if (initializer->first)
            {
                fail(rt, "Runtime error: class '%.*s' takes no constructor arguments",
                     (int)type->value_length, type->value);
                return;
            }
            if (lookup(env, node))
            {
                fail(rt, "Runtime error: variable '%.*s' is already declared",
                     (int)node->value_length, node->value);
                return;
            }

            size_t field_count = 0;
            for (const Node *field = struct_fields(definition); field; field = field->next)
            {
                field_count++;
            }
            if (field_count > SIZE_MAX / sizeof(Value))
            {
                fail(rt, "Error: out of memory");
                return;
            }

            Structure *instance = memory(rt, sizeof(*instance));
            if (!instance)
            {
                return;
            }
            instance->refs = 1;
            instance->definition = definition;
            instance->field_count = 0;
            instance->fields = memory(rt, field_count * sizeof(*instance->fields));
            if (!instance->fields)
            {
                release_memory(rt, instance);
                return;
            }

            for (const Node *field = struct_fields(definition); field && !rt->failed; field = field->next)
            {
                Value value = default_field_value(rt, field);
                if (!rt->failed)
                {
                    instance->fields[instance->field_count++] = value;
                }
                else
                {
                    release(rt, value);
                }
            }
            if (rt->failed)
            {
                release(rt, (Value){.kind = V_STRUCT, .as.structure = instance});
                return;
            }

            bind(rt, env, node, (Value){.kind = V_STRUCT, .as.structure = instance});
            release(rt, (Value){.kind = V_STRUCT, .as.structure = instance});
            return;
        }

        if (is_kind(initializer, "structInitializer"))
        {
            fail(rt, "Runtime error: class '%.*s' must be initialized with %.*s()",
                 (int)type->value_length, type->value,
                 (int)type->value_length, type->value);
            return;
        }
    }

    if (!is_kind(initializer, "structInitializer"))
    {
        if (lookup(env, node))
        {
            fail(rt, "Runtime error: variable '%.*s' is already declared",
                 (int)node->value_length, node->value);

            return;
        }

        Value value = evaluate(rt, env, initializer);
        if (!rt->failed && value.kind != V_STRUCT)
        {
            fail(rt, "Runtime error: initializer for '%.*s' must be a struct",
                 (int)type->value_length, type->value);
        }
        else if (!rt->failed && value.as.structure->definition != definition)
        {
            fail(rt, "Runtime error: initializer must have type '%.*s'",
                 (int)type->value_length, type->value);
        }

        if (!rt->failed)
        {
            Value copy = clone_structure(rt, value);
            if (!rt->failed)
            {
                bind(rt, env, node, copy);
                release(rt, copy);
            }
        }

        release(rt, value);
        return;
    }

    size_t field_count = 0, initializer_count = 0;
    for (const Node *field = struct_fields(definition); field; field = field->next)
    {
        field_count++;
    }

    for (const Node *item = initializer ? initializer->first : NULL; item; item = item->next)
    {
        initializer_count++;
    }

    if (field_count != initializer_count)
    {
        fail(rt, "Runtime error: struct '%.*s' expects %zu initializers",
             (int)type->value_length, type->value, field_count);
        return;
    }

    if (lookup(env, node))
    {
        fail(rt, "Runtime error: variable '%.*s' is already declared",
             (int)node->value_length, node->value);
        return;
    }

    Structure *structure = memory(rt, sizeof(*structure));
    if (!structure)
    {
        return;
    }

    structure->refs = 1;
    structure->definition = definition;
    structure->field_count = field_count;

    if (field_count > SIZE_MAX / sizeof(*structure->fields))
    {
        release_memory(rt, structure);
        fail(rt, "Error: out of memory");

        return;
    }

    structure->fields = memory(rt, field_count * sizeof(*structure->fields));
    if (!structure->fields)
    {
        release_memory(rt, structure);
        return;
    }

    const Node *field = struct_fields(definition);
    const Node *value_node = initializer->first;

    size_t initialized = 0;
    while (field && value_node && !rt->failed)
    {
        Value value = evaluate(rt, env, value_node);
        if (!rt->failed && !field_type_matches(field, value))
        {
            fail(rt, "Runtime error: field '%.*s' must be %.*s",
                 (int)field->value_length, field->value,
                 (int)field->first->value_length, field->first->value);
        }

        if (!rt->failed)
        {
            structure->fields[initialized++] = retain(value);
        }

        release(rt, value);

        field = field->next;
        value_node = value_node->next;
    }

    if (rt->failed)
    {
        structure->field_count = initialized;
        release(rt, (Value){.kind = V_STRUCT, .as.structure = structure});

        return;
    }

    bind(rt, env, node, (Value){.kind = V_STRUCT, .as.structure = structure});
    release(rt, (Value){.kind = V_STRUCT, .as.structure = structure});
}

static void assign_member(Runtime *rt, Environment *env, const Node *node)
{
    const Node *target = node->first;
    const Node *base = target ? target->first : NULL;
    const Node *field_name = target;

    Value value = evaluate(rt, env, node->first->next);
    Variable *variable = !rt->failed && is_kind(base, "variable") ? lookup(env, base) : NULL;

    size_t index = 0;
    const Node *field = NULL;

    if (!rt->failed && !variable)
    {
        fail(rt, "Runtime error: assignment target must be a struct variable");
    }
    else if (!rt->failed && variable->value.kind != V_STRUCT)
    {
        fail(rt, "Runtime error: member access requires a struct");
    }
    else if (!rt->failed &&
             !(field = find_struct_field(variable->value.as.structure->definition, field_name, &index)))
    {
        fail(rt, "Runtime error: struct has no field '%.*s'",
             (int)field_name->value_length, field_name->value);
    }
    else if (!rt->failed &&
             !member_accessible(env, variable->value.as.structure->definition, field))
    {
        fail(rt, "Runtime error: field '%.*s' is private",
             (int)field_name->value_length, field_name->value);
    }
    else if (!rt->failed && !field_type_matches(field, value))
    {
        fail(rt, "Runtime error: field '%.*s' must be %.*s",
             (int)field->value_length, field->value,
             (int)field->first->value_length, field->first->value);
    }

    if (!rt->failed)
    {
        Value copy = clone_structure(rt, variable->value);
        if (!rt->failed)
        {
            release(rt, copy.as.structure->fields[index]);
            copy.as.structure->fields[index] = retain(value);

            release(rt, variable->value);
            variable->value = copy;
        }
        else
        {
            release(rt, copy);
        }
    }

    release(rt, value);
}

static int execute_statement(Runtime *rt, Environment *env, const Node *node, Value *returned)
{
    if (!enter(rt))
    {
        return 0;
    }

    int result = 0;
    if (is_kind(node, "expressionStatement"))
    {
        Value value = evaluate(rt, env, node->first);
        release(rt, value);
    }
    else if (is_kind(node, "unary") &&
        (is_value(node, "PreIncrement") || is_value(node, "PreDecrement") ||
         is_value(node, "PostIncrement") || is_value(node, "PostDecrement")))
    {
        Value value = evaluate(rt, env, node);
        release(rt, value);
    }
    else if (is_kind(node, "declare") || is_kind(node, "assign"))
    {
        Value value = evaluate(rt, env, node->first);
        Variable *variable = rt->failed ? NULL : lookup(env, node);
        if (!rt->failed && is_kind(node, "declare"))
        {
            if (variable)
            {
                fail(rt, "Runtime error: variable '%.*s' is already declared", (int)node->value_length, node->value);
            }
            else
            {
                Value stored = value.kind == V_STRUCT ? clone_structure(rt, value) : value;
                if (!rt->failed)
                {
                    bind(rt, env, node, stored);

                    if (value.kind == V_STRUCT)
                    {
                        release(rt, stored);
                    }
                }
            }
        }
        else if (!rt->failed)
        {
            if (!variable)
            {
                fail(rt, "Runtime error: assignment to undefined variable '%.*s'", (int)node->value_length, node->value);
            }
            else
            {
                Value replacement = value.kind == V_STRUCT ? clone_structure(rt, value) : retain(value);
                if (rt->failed)
                {
                    release(rt, replacement);
                    release(rt, value);
                    rt->depth--;

                    return 0;
                }

                release(rt, variable->value);
                variable->value = replacement;
            }
        }

        release(rt, value);
    }
    else if (is_kind(node, "structDeclare"))
    {
        struct_declare(rt, env, node);
    }
    else if (is_kind(node, "memberAssign"))
    {
        assign_member(rt, env, node);
    }
    else if (is_kind(node, "arrayDeclare"))
    {
        array_declare(rt, env, node);
    }
    else if (is_kind(node, "arrayAssign"))
    {
        if (!node->first || !node->first->next)
        {
            fail(rt, "Error: invalid runtime AST");
            rt->depth--;

            return 0;
        }

        Value position = evaluate(rt, env, node->first);
        Value value = rt->failed ? none() : evaluate(rt, env, node->first->next);

        Variable *variable = rt->failed ? NULL : lookup(env, node);
        size_t index = 0;
        if (!rt->failed && !variable)
        {
            fail(rt, "Runtime error: assignment to undefined variable '%.*s'", (int)node->value_length, node->value);
        }
        else if (!rt->failed && variable->value.kind != V_ARRAY)
        {
            fail(rt, "Runtime error: only arrays can be indexed");
        }
        else if (!rt->failed && position.kind != V_INT)
        {
            fail(rt, "Runtime error: array index must be an integer");
        }
        else if (!rt->failed && value.kind != V_INT)
        {
            fail(rt, "Runtime error: Array<int> elements must be integers");
        }
        else if (!rt->failed && index_value(rt, variable->value, position, &index))
        {
            Value array = make_array(rt, variable->value.as.array->length);
            if (!rt->failed)
            {
                memcpy(array.as.array->data, variable->value.as.array->data,
                       array.as.array->length * sizeof(int64_t));

                array.as.array->data[index] = value.as.integer;
                release(rt, variable->value);
                variable->value = array;
            }
        }

        release(rt, position);
        release(rt, value);
    }
    else if (is_kind(node, "print"))
    {
        Value value = evaluate(rt, env, node->first);
        if (!rt->failed)
        {
            print_value(rt, value);
        }

        release(rt, value);
    }
    else if (is_kind(node, "return"))
    {
        *returned = evaluate(rt, env, node->first);
        result = !rt->failed;
    }
    else if (is_kind(node, "if"))
    {
        if (!node->first || !node->first->next || !node->first->next->next)
        {
            fail(rt, "Error: invalid runtime AST");
            rt->depth--;

            return 0;
        }

        const Node *yes = node->first->next;
        const Node *branch = condition(rt, env, node->first) ? yes : yes->next;

        if (!rt->failed)
        {
            result = statements(rt, env, branch->first, returned);
        }
    }
    else if (is_kind(node, "while"))
    {
        if (!node->first || !node->first->next)
        {
            fail(rt, "Error: invalid runtime AST");
            rt->depth--;

            return 0;
        }

        const Node *body = node->first->next;
        while (!rt->failed && condition(rt, env, node->first))
        {
            if ((result = statements(rt, env, body->first, returned)))
            {
                break;
            }
        }
    }
    else if (is_kind(node, "for"))
    {
        if (!node->first || !node->first->next || !node->first->next->next ||
            !node->first->next->next->next)
        {
            fail(rt, "Error: invalid runtime AST");
            rt->depth--;

            return 0;
        }
        const Node *initial = node->first;
        const Node *test = initial->next;
        const Node *update = test->next;
        const Node *body = update->next;

        execute_statement(rt, env, initial, returned);
        while (!rt->failed && condition(rt, env, test))
        {
            if ((result = statements(rt, env, body->first, returned)))
            {
                break;
            }

            if (!rt->failed)
            {
                execute_statement(rt, env, update, returned);
            }
        }
    }
    else
    {
        fail(rt, "Error: unsupported statement '%s'", node->kind);
    }

    rt->depth--;
    return result;
}

static int statements(Runtime *rt, Environment *env, const Node *first, Value *returned)
{
    for (const Node *node = first; node && !rt->failed; node = node->next)
    {
        if (!is_kind(node, "typedef") && !is_kind(node, "class") &&
            execute_statement(rt, env, node, returned))
        {
            return 1;
        }
    }

    return 0;
}

static int valid_shape(const Node *node)
{
    if (!node || !node->kind)
    {
        return 0;
    }

    int arity = -1;
    int has_value = 0;
    if (is_kind(node, "program") || is_kind(node, "block") || is_kind(node, "parameters"))
    {
        arity = -1;
    }
    else if (is_kind(node, "call") || is_kind(node, "methodCall") || is_kind(node, "arrayDeclare") ||
             is_kind(node, "class") || is_kind(node, "field") || is_kind(node, "method"))
    {
        has_value = 1;
    }
    else if (is_kind(node, "import") || is_kind(node, "integer") || is_kind(node, "double") ||
             is_kind(node, "string") || is_kind(node, "boolean") || is_kind(node, "variable") ||
             is_kind(node, "type"))
    {
        arity = 0;
        has_value = 1;
    }
    else if (is_kind(node, "declare") || is_kind(node, "assign") ||
             is_kind(node, "parameter") || is_kind(node, "unary") ||
             is_kind(node, "member") || is_kind(node, "typedef"))
    {
        arity = 1;
        has_value = 1;
    }
    else if (is_kind(node, "structDeclare") || is_kind(node, "memberAssign"))
    {
        arity = 2;
        has_value = 1;
    }
    else if (is_kind(node, "return") || is_kind(node, "print") || is_kind(node, "length") ||
             is_kind(node, "expressionStatement") ||
             is_kind(node, "stringLength") || is_kind(node, "stringReverse"))
    {
        arity = 1;
    }
    else if (is_kind(node, "arrayAssign") || is_kind(node, "binary"))
    {
        arity = 2;
        has_value = 1;
    }
    else if (is_kind(node, "index") || is_kind(node, "while") || is_kind(node, "stringCompare") ||
             is_kind(node, "stringConcat") || is_kind(node, "stringReverseCharacter"))
    {
        arity = 2;
    }
    else if (is_kind(node, "if") || is_kind(node, "function"))
    {
        arity = 3;
    }
    else if (is_kind(node, "for"))
    {
        arity = 4;
    }
    else if (is_kind(node, "struct") || is_kind(node, "structInitializer"))
    {
        arity = -1;
    }
    else if (is_kind(node, "private"))
    {
        arity = 0;
    }
    else
    {
        return 0;
    }

    if (has_value && !node->value)
    {
        return 0;
    }

    size_t count = 0;
    for (const Node *child = node->first; child; child = child->next)
    {
        if (child->parent != node)
        {
            return 0;
        }

        count++;
    }

    if (arity >= 0 && count != (size_t)arity)
    {
        return 0;
    }

    if (is_kind(node, "function") &&
        (!is_kind(node->first, "parameters") || !is_kind(node->first->next, "type") ||
         !is_kind(node->first->next->next, "block")))
    {
        return 0;
    }

    if (is_kind(node, "parameter") && !is_kind(node->first, "type"))
    {
        return 0;
    }

    if (is_kind(node, "methodCall") && !node->first)
        return 0;
    if (is_kind(node, "class") && !is_kind(node->first, "struct"))
        return 0;
    if (is_kind(node, "field") || is_kind(node, "method"))
    {
        if ((is_kind(node, "field") && !is_kind(node->first, "type")) ||
            (is_kind(node, "method") && !is_kind(node->first, "function")) ||
            (node->first->next &&
             (!is_kind(node->first->next, "private") || node->first->next->next)))
            return 0;
    }

    return 1;
}

int execute_minilang(const Node *root, FILE *output, FILE *errors, size_t memory_limit)
{
    Runtime rt = {.output = output, .errors = errors, .first_output = 1, .memory_limit = memory_limit, .program = root};
    if (!is_kind(root, "program"))
    {
        fail(&rt, "Error: invalid runtime AST");
        return 1;
    }

    int has_array = 0, has_string = 0, uses_array = 0, uses_string = 0;
    const Node *node = root;
    for (;;)
    {
        if (!valid_shape(node))
        {
            fail(&rt, "Error: invalid runtime AST");
            return 1;
        }

        if (is_kind(node, "double"))
        {
            read_double(&rt, node);

            if (rt.failed)
            {
                return 1;
            }
        }

        if (is_kind(node, "arrayDeclare") || is_kind(node, "arrayAssign") ||
            is_kind(node, "index") || is_kind(node, "length"))
        {
            uses_array = 1;
        }

        if (is_kind(node, "string") || is_kind(node, "stringLength") ||
            is_kind(node, "stringCompare") || is_kind(node, "stringConcat") ||
            is_kind(node, "stringReverse") || is_kind(node, "stringReverseCharacter"))
        {
            uses_string = 1;
        }

        if (node->first)
        {
            node = node->first;
        }
        else
        {
            while (node != root && !node->next)
            {
                node = node->parent;
            }

            if (node == root)
            {
                break;
            }

            node = node->next;
        }
    }

    for (node = root->first; node && is_kind(node, "import"); node = node->next)
    {
        if (is_value(node, "Array"))
        {
            has_array = 1;
        }
        else if (is_value(node, "String"))
        {
            has_string = 1;
        }
        else
        {
            fail(&rt, "Compile error: unknown module '%.*s'", (int)node->value_length, node->value);
            return 1;
        }
    }

    if (uses_array && !has_array)
    {
        fail(&rt, "Compile error: Array requires import \"Array\"");
    }
    else if (uses_string && !has_string)
    {
        fail(&rt, "Compile error: String requires import \"String\"");
    }

    if (rt.failed)
    {
        return 1;
    }

    for (const Node *definition = root->first; definition; definition = definition->next)
    {
        if (!is_kind(definition, "typedef") && !is_kind(definition, "class"))
        {
            continue;
        }

        if (!is_kind(definition->first, "struct"))
        {
            fail(&rt, "Compile error: type declaration must contain a struct");
            break;
        }

        for (const Node *previous = root->first; previous != definition; previous = previous->next)
        {
            if ((is_kind(previous, "typedef") || is_kind(previous, "class")) &&
                previous->value_length == definition->value_length &&
                memcmp(previous->value, definition->value, definition->value_length) == 0)
            {
                fail(&rt, "Compile error: type '%.*s' is already declared",
                     (int)definition->value_length, definition->value);
                break;
            }
        }

        for (const Node *field = struct_fields(definition); field && !rt.failed; field = field->next)
        {
            const Node *field_type = field->first;
            if (!is_value(field_type, "int") && !is_value(field_type, "double") &&
                !is_value(field_type, "string") && !is_value(field_type, "bool"))
            {
                fail(&rt, "Compile error: unsupported type '%.*s' for struct field '%.*s'",
                     field_type ? (int)field_type->value_length : 0,
                     field_type && field_type->value ? field_type->value : "",
                     (int)field->value_length, field->value);
            }

            for (const Node *previous = struct_fields(definition); previous != field; previous = previous->next)
            {
                if (previous->value_length == field->value_length &&
                    memcmp(previous->value, field->value, field->value_length) == 0)
                {
                    fail(&rt, "Compile error: duplicate field '%.*s' in type '%.*s'",
                         (int)field->value_length, field->value,
                         (int)definition->value_length, definition->value);
                    break;
                }
            }
        }

        for (const Node *method = definition->first->next;
             is_kind(definition, "class") && method && !rt.failed; method = method->next)
        {
            if (!is_kind(method, "method"))
            {
                fail(&rt, "Error: invalid runtime AST");
                break;
            }

            if (find_struct_field(definition, method, NULL))
            {
                fail(&rt, "Compile error: duplicate member '%.*s' in type '%.*s'",
                     (int)method->value_length, method->value,
                     (int)definition->value_length, definition->value);

                break;
            }

            for (const Node *previous = definition->first->next; previous != method; previous = previous->next)
            {
                if (previous->value_length == method->value_length &&
                    memcmp(previous->value, method->value, method->value_length) == 0)
                {
                    fail(&rt, "Compile error: duplicate member '%.*s' in type '%.*s'",
                         (int)method->value_length, method->value,
                         (int)definition->value_length, definition->value);

                    break;
                }
            }

            for (const Node *parameter = method->first->first->first;
                 parameter && !rt.failed; parameter = parameter->next)
            {
                if (is_value(parameter, "this"))
                {
                    fail(&rt, "Compile error: method parameter cannot be named 'this'");
                }
            }
        }

        if (rt.failed)
        {
            break;
        }
    }

    if (rt.failed)
    {
        return 1;
    }

    Environment env = {0};
    Value returned = none();
    fputc('[', output);

    const Node *statement = root->first;
    while (statement && is_kind(statement, "import"))
    {
        statement = statement->next;
    }

    statements(&rt, &env, statement, &returned);
    release(&rt, returned);
    clear_environment(&rt, &env);

    if (rt.memory_used != 0)
    {
        fail(&rt, "Error: runtime memory accounting mismatch");
    }

    if (!rt.failed)
    {
        fputs("]\n", output);

        if (fflush(output) == EOF || ferror(output))
        {
            fail(&rt, "Error: could not write output");
        }
    }

    return rt.failed ? 1 : 0;
}
