#include "frm/knet.h"
#include "global/_io.h"

/*
커널의 내장 네트워크 모듈
*/

uint16_t ipv4_checksum(const void *data, size_t len)
{
    const uint16_t *ptr = (const uint16_t *)data;
    uint32_t sum = 0;

    while (len > 1)
    {
        sum += *ptr++;
        len -= 2;
    }
    if (len == 1)
    {
        sum += *(const uint8_t *)ptr;
    }

    // 캐리(상위 16비트)를 하위 16비트에 계속 더함
    while (sum >> 16)
    {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return (uint16_t)(~sum);
}

void knet(void)
{
}