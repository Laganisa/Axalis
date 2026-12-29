#include "frm/knet.h"
#include "manage/_nm.h"
#include "_macro.h"

static inline uint16_t htons(uint16_t value)
{
    return __builtin_bswap16(value);
}

#define ntohs(x) htons(x)

#pragma region ipv4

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

    while (sum >> 16)
    {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return (uint16_t)(~sum);
}

uint32_t ipv4_next_hop(const netif_t *nif, uint32_t dst)
{
    if (nif == NULL)
    {
        return 0;
    }

    return ((dst & nif->netmask) == (nif->ip_addr & nif->netmask)) ? dst : nif->gateway;
}

int ipv4_output(netif_t *nif,
                uint32_t dst,
                uint8_t proto,
                const void *payload,
                uint16_t len)
{
    if (nif == NULL || (payload == NULL && len != 0) ||
        (uint32_t)len + 20 > nif->mtu || (uint32_t)len + 20 > 1500)
    {
        return -1;
    }

    uint32_t next_hop = ipv4_next_hop(nif, dst);
    if (next_hop == 0)
    {
        return -1;
    }

    uint8_t next_hop_ip[4];
    memcpy(next_hop_ip, &next_hop, sizeof(next_hop_ip));

    uint8_t next_hop_mac[6];

    if (!knet_arp_lookup(next_hop_ip, next_hop_mac))
    {
        (void)knet_arp_request(next_hop_ip);
        return -1;
    }

    static uint8_t buf[1500];
    static uint16_t ip_id;
    ipv4_hdr_t *new_ip_hdr = (ipv4_hdr_t *)buf;

    new_ip_hdr->ver_ihl = 0x45;
    new_ip_hdr->tos = 0;
    new_ip_hdr->total_len = htons((uint16_t)(len + 20));
    new_ip_hdr->id = htons(ip_id++);
    new_ip_hdr->flags_frag = htons(0x4000);
    new_ip_hdr->ttl = 64;
    new_ip_hdr->protocol = proto;
    new_ip_hdr->src_ip = nif->ip_addr;
    new_ip_hdr->dst_ip = dst;
    new_ip_hdr->checksum = 0;
    new_ip_hdr->checksum = ipv4_checksum(new_ip_hdr, 20);

    if (len != 0)
    {
        memcpy(buf + 20, payload, len);
    }

    nm_cap(next_hop_mac, buf, (uint16_t)(len + 20), 0x0008);
    return 0;
}

void ipv4_input(netif_t *nif, const uint8_t *pkt, size_t len)
{
    if (nif == NULL || pkt == NULL || len < 20)
    {
        return;
    }

    const ipv4_hdr_t *hdr = (const ipv4_hdr_t *)pkt;
    size_t ihl = (hdr->ver_ihl & 0x0F) * 4;
    uint16_t total = htons(hdr->total_len);

    if ((hdr->ver_ihl >> 4) != 4 ||
        ihl < 20 ||
        ihl > len ||
        total < ihl ||
        total > len ||
        ipv4_checksum(hdr, ihl) != 0 ||
        hdr->dst_ip != nif->ip_addr ||
        (htons(hdr->flags_frag) & 0x3FFF))
    {
        return;
    }

    puts("IPV4 RX OK\n");
}

#pragma endregion

#pragma region icmp

void icmp_input(
    netif_t *nif,
    uint32_t src,
    const uint8_t *data,
    size_t len)
{

    const icmp_hdr_t *hdr = (const icmp_hdr_t *)data;

    if (
        len < 8 ||
        ipv4_checksum(data, len))
    {
        return;
    }

    // type == 8
    if (1)
    {
    }
    // type == 0
    else if (1)
    {
        /* code */
    }
    else
    {
        return;
    }
}

int icmp_puts_request(netif_t *nif, uint32_t dst, uint16_t id, uint16_t seq)
{

    icmp_hdr_t *new_icmp_hdr;

    new_icmp_hdr->type = 8;
    new_icmp_hdr->code = 0;
    new_icmp_hdr->id = htons(id);
    new_icmp_hdr->seq = htos(seq);

    new_icmp_hdr->checksum = 0;

    // ??

    ipv4_output(nif, dst, 1, 1, 1);
}

#pragma endregion