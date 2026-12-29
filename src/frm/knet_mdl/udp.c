#include "frm/knet.h"
#include "manage/_nm.h"
#include "_macro.h"
#include "global/_io.h"
#include "tools/_asm.h"

int udp_output(
    netif_t *nif,
    uint32_t dst,
    uint16_t src_port,
    uint16_t dst_port,
    const void *data,
    uint16_t len)
{
    if (nif == NULL ||
        (data == NULL && len != 0) ||
        (uint32_t)len + 28 > nif->mtu ||
        (uint32_t)len + 28 > 1500)
    {
        return -1;
    }

    uint8_t buf[1500];
    udp_hdr_t *hdr = (udp_hdr_t *)buf;

    hdr->src_port = htons(src_port);
    hdr->dst_port = htons(dst_port);
    hdr->len = htons(len + 8);
    hdr->checksum = 0;

    if (len != 0)
    {
        memcpy(buf + 8, data, len);
    }

    return ipv4_output(nif, dst, 17, buf, len + 8);
}

void udp_input(
    netif_t *nif,
    uint32_t src,
    const uint8_t *data,
    size_t len)
{
    if (nif == NULL ||
        data == NULL ||
        len < sizeof(udp_hdr_t))
    {
        return;
    }

    const udp_hdr_t *hdr = (const udp_hdr_t *)data;

    uint16_t udp_len = ntohs(hdr->len);

    if (udp_len < sizeof(udp_hdr_t) ||
        udp_len > len)
    {
        return;
    }

    uint16_t dst_port = ntohs(hdr->dst_port);
    if (!udp_is_open(&nm_connect, dst_port))
    {
        return;
    }

    const uint8_t *src_ip = (const uint8_t *)&src;
    puts("UDP RX ");
    for (uint8_t i = 0; i < 4; i++)
    {
        put_uint(src_ip[i]);
        if (i < 3)
        {
            putchar('.');
        }
    }
    puts(":");
    put_uint(ntohs(hdr->src_port));
    puts(" -> ");
    put_uint(dst_port);
    puts(": ");

    for (uint16_t i = sizeof(udp_hdr_t); i < udp_len; i++)
    {
        uint8_t character = data[i];
        if (character >= 32 && character <= 126)
        {
            putchar((int8_t)character);
        }
        else
        {
            putchar('.');
        }
    }
    puts("\n");
}
int udp_open(NMv1_connect *cnct, uint16_t port)
{
    if (cnct == NULL ||
        port == 0)
    {
        return -1;
    }

    int slot = -1;

    for (int i = 0; i < NETWORK_PORT_SIZE; i++)
    {
        if (cnct->mmg_port[i] == port)
        {
            return -1;
        }

        if (slot == -1 &&
            cnct->mmg_port[i] == 0)
        {
            slot = i;
        }
    }

    if (slot == -1)
    {
        return -1;
    }

    cnct->mmg_port[slot] = port;
    return 0;
}

int udp_close(NMv1_connect *cnct, uint16_t port)
{
    if (cnct == NULL ||
        port == 0)
    {
        return -1;
    }

    for (int i = 0; i < NETWORK_PORT_SIZE; i++)
    {
        if (cnct->mmg_port[i] == port)
        {
            cnct->mmg_port[i] = 0;
            return 0;
        }
    }

    return -1;
}

uint8_t udp_is_open(NMv1_connect *cnct, uint16_t port)
{
    if (cnct == NULL ||
        port == 0)
    {
        return 0;
    }

    for (int i = 0; i < NETWORK_PORT_SIZE; i++)
    {
        if (cnct->mmg_port[i] == port)
        {
            return 1;
        }
    }

    return 0;
}