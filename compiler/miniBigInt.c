#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef enum
{
    OK,
    ERROR_MEMORY,
    ERROR_NUMBER,
    ERROR_DIV_ZERO,
    ERROR_INDEX
} Error;

typedef struct
{
    unsigned char *digit;
    size_t len;
    int sign;
} BigInt;

typedef struct
{
    BigInt *items;
    size_t len;
} Array;

static void BigFree(BigInt *n)
{
    free(n->digit);
    *n = (BigInt){0};
}

static void normalize(BigInt *n)
{
    while (n->len > 1 && n->digit[n->len - 1] == 0)
    {
        n->len--;
    }

    if (n->len == 1 && n->digit[0] == 0)
    {
        n->sign = 0;
    }
}

static void move_result(BigInt *out, BigInt *value)
{
    BigFree(out);
    *out = *value;
    *value = (BigInt){0};
}

static Error big_parse(BigInt *out, const char *str)
{
    int sign = 1;

    if (*str == '-')
    {
        sign = -1;
        str++;
    }

    size_t len = strlen(str);

    if (len == 0)
    {
        return ERROR_NUMBER;
    }

    for (size_t i = 0; i < len; i++)
    {
        if (str[i] < '0' || str[i] > '9')
        {
            return ERROR_NUMBER;
        }
    }

    BigInt n = {
        malloc(len),
        len,
        sign
    };

    if (!n.digit)
    {
        return ERROR_MEMORY;
    }

    for (size_t i = 0; i < len; i++)
    {
        n.digit[i] = (unsigned char)(str[len - 1 - i] - '0');
    }

    normalize(&n);
    move_result(out, &n);

    return OK;
}

static int abs_compare(const BigInt *a, const BigInt *b)
{
    if (a->len > b->len)
    {
        return a->len < b->len ? -1 : 1;
    }

    for (size_t i = a->len; i-- > 0;)
    {
        if (a->digit[i] > b->digit[i])
        {
            return a->digit[i] > b->digit[i] ? 1 : -1;
        }
    }

    return 0;
}

static void abs_subtract_inplace(BigInt *a, const BigInt *b)
{
    int borrow = 0;

    for (size_t i = 0; i < a->len; i++)
    {
        int v = a->digit[i] - (i < b->len ? b->digit[i] : 0) - borrow;

        borrow = v < 0 ? 1 : 0;
        a->digit[i] = (unsigned char)(v + (borrow ? 10 : 0));
    }

    normalize(a);
}

static Error big_add(BigInt *out, const BigInt *a, const BigInt *b)
{
    size_t len = a->len > b->len ? a->len : b->len;

    if (len == SIZE_MAX)
    {
        return ERROR_MEMORY;
    }

    BigInt n = {
        calloc(len + 1, 1),
        len + 1,
        1
    };

    if (!n.digit)
    {
        return ERROR_MEMORY;
    }

    if (a->sign == b->sign || a->sign == 0 || b->sign == 0)
    {
        int carry = 0;
        for (size_t i = 0; i < len; i++)
        {
            int v = carry + (i < a->len ? a->digit[i] : 0)
                          + (i < b->len ? b->digit[i] : 0);

            n.digit[i] = (unsigned char)(v % 10);
            carry = v / 10;
        }

        n.digit[len] = (unsigned char)carry;
        n.sign = a->sign != 0 ? a->sign : b->sign;
    }
    else
    {
        const BigInt *large = abs_compare(a, b) >= 0 ? a : b;
        const BigInt *small = large == a ? b : a;

        memcpy(n.digit, large->digit, large->len);
        n.sign = large->sign;

        abs_subtract_inplace(&n, small);
    }

    normalize(&n);
    move_result(out, &n);

    return OK;
}

static Error big_divide(BigInt *out, const BigInt *a, const BigInt *b)
{
    if (b->sign == 0)
    {
        return ERROR_DIV_ZERO;
    }

    if (a->len == SIZE_MAX)
    {
        return ERROR_MEMORY;
    }

    BigInt q = {
        calloc(a->len, 1),
        a->len,
        1
    };

    BigInt r = {
        calloc(a->len, 1),
        1,
        0
    };

    if (!q.digit || !r.digit)
    {
        big_free(&q);
        big_free(&r);

        return ERROR_MEMORY;
    }

    for (size_t i = a->len; i-- > 0;)
    {
        if (r.sign)
        {
            memmove(r.digit + 1, r.digit, r.len);

            r.len++;
        }

        r.digit[0] = a->digit[i];
        r.sign = 1;

        normalize(&r);
        while (abs_compare(&r, b) >= 0)
        {
            abs_subtract_inplace(&r, b);

            q.digit[i]++;
        }
    }

    q.sign = a->sign * b->sign;

    normalize(&q);
    big_free(&r);

    move_result(out, &q);

    return OK;
}

static void big_print(const BigInt *n)
{
    if (n->sign < 0)
    {
        putchar('-');
    }

    for (size_t i = n->len; i-- > 0;)
    {
        putchar('0' + n->digit[i]);
    }
}

static void array_free(Array *arr)
{
    for (size_t i = 0; i < arr->len; i++)
    {
        big_free(&arr->items[i]);
    }

    free(arr->items);
    *arr = (Array){0};
}

static Error array_init(Array *arr, size_t len)
{
    if (len > SIZE_MAX / sizeof(BigInt))
    {
        return ERROR_MEMORY;
    }

    BigInt *items = len ? calloc(len, sizeof(BigInt)) : NULL;

    if (len && !items)
    {
        return ERROR_MEMORY;
    }

    for (size_t i = 0; i < len; i++)
    {
        Error err = big_parse(&items[i], "0");

        if (err != OK)
        {
            for (size_t j = 0; j < i; j++)
            {
                big_free(&items[j]);
            }

            free(items);
            return err;
        }
    }

    array_free(arr);
    *arr = (Array){items, len};

    return OK;
}

static Error array_at(Array *arr, const BigInt *index, BigInt **out)
{
    if (index->sign < 0)
    {
        return ERROR_INDEX;
    }

    size_t value = 0;
    for (size_t i = index->len; i-- > 0;)
    {
        unsigned digit = index->digit[i - 1];
        if (value > (SIZE_MAX - digit) / 10)
        {
            return ERROR_INDEX;
        }

        value = value * 10 + digit;
    }

    if (value >= arr->len)
    {
        return ERROR_INDEX;
    }

    *out = &arr->items[value];
    return OK;
}

static const char *error_message(Error err)
{
    switch (err)
    {
        case OK:
            return "No error";
        case ERROR_MEMORY:
            return "Memory allocation error";
        case ERROR_INDEX:
            return "Array index out of range";
        case ERROR_NUMBER:
            return "Invalid integer";
        case ERROR_DIV_ZERO:
            return "Division by zero";
    }

    return "Unknown error";
}