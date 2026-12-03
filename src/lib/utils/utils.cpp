#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include "utils.h"

/*==================================================
                 STRINGS
====================================================*/

bool utils_is_numeric(const char *str)
{
    if (!str)
        return false;

    if (*str == '-' || *str == '+')
        str++;

    if (*str == '\0')
        return false;

    while (*str)
    {
        if (!isdigit((unsigned char)*str))
            return false;
        str++;
    }

    return true;
}

void utils_to_uppercase(char *str)
{
    while (*str)
    {
        *str = toupper((unsigned char)*str);
        str++;
    }
}

//utils_strcopy_safe(cfg->customer[0], "Abc", sizeof(cfg->customer[0]));
void utils_strcopy_safe(char *dst, const char *src, size_t size)
{
    if (size == 0) return;

    size_t i;

    for (i = 0; i < size - 1 && src[i] != '\0'; i++)
        dst[i] = src[i];

    dst[i] = '\0';
}

/*==================================================
                 CONVERT
====================================================*/

bool utils_parse_int32(const char *token, int32_t *out)
{
    if (!out || !utils_is_numeric(token))
        return false;

    errno = 0;
    char *end = NULL;
    const long value = strtol(token, &end, 10);

    if (errno == ERANGE || *end != '\0' || value < INT32_MIN || value > INT32_MAX)
        return false;

    *out = static_cast<int32_t>(value);
    return true;
}

const char* enum_toString(int value,
                          const char* const table[],
                          int count)
{
    if (value >= 0 && value < count)
        return table[value];

    return "UNKNOWN";
}
