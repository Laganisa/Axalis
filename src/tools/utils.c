#include "tools/_utils.h"

size_t kstrlen(const char *str)
{
    const char *p = str;

    while (*p)
    {
        p++;
    }

    return (size_t)(p - str);
}

// 네트워크 잡 함수들이 들어갈 예정