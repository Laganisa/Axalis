#include "frm/knet.h"
#include "manage/_nm.h"
#include "_macro.h"
#include "global/_io.h"
#include "tools/_asm.h"

netif_t knet_netif = {
    .ip_addr = 0x0F02000A,
    .netmask = 0x00FFFFFF,
    .gateway = 0x0202000A,
    .mtu = 1500};

volatile uint8_t icmp_ping_reply_received;

static volatile uint16_t icmp_ping_expected_id;
static volatile uint16_t icmp_ping_expected_seq;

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

    uint32_t next_hop;
    if (route_lookup(dst, &next_hop) == 0)
    {
        return next_hop;
    }

    if ((dst & nif->netmask) == (nif->ip_addr & nif->netmask))
    {
        return dst;
    }

    return nif->gateway;
}

int ipv4_output(netif_t *nif,
                uint32_t dst,
                uint8_t proto,
                const void *payload,
                uint16_t len)
{
    if (nif == NULL ||
        (payload == NULL && len != 0) ||
        (uint32_t)len + 20 > nif->mtu ||
        (uint32_t)len + 20 > 1500)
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

    uint8_t buf[1500];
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

    if (!nm_cap(next_hop_mac, buf, (uint16_t)(len + 20), 0x0008))
    {
        return -1;
    }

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

    // icmp
    if (hdr->protocol == 1)
    {
        icmp_input(
            nif,
            hdr->src_ip,
            pkt + ihl,
            total - ihl);
    }
    // tcp
    else if (hdr->protocol == 6)
    {
        tcp_input(
            nif,
            hdr,
            pkt + ihl,
            total - ihl);
    }
    // udp
    else if (hdr->protocol == 17)
    {
        udp_input(
            nif,
            hdr->src_ip,
            pkt + ihl,
            total - ihl);
    }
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
        nif == NULL ||
        data == NULL ||
        len < 8 ||
        ipv4_checksum(data, len))
    {
        return;
    }

    // type == 8
    if (hdr->type == 8)
    {
        if (hdr->code != 0 || len > 1500)
        {
            return;
        }

        uint8_t reply[1500];
        memcpy(reply, data, len);
        reply[0] = 0;
        reply[2] = 0;
        reply[3] = 0;

        uint16_t checksum = ipv4_checksum(reply, len);
        reply[2] = (uint8_t)checksum;
        reply[3] = (uint8_t)(checksum >> 8);

        (void)ipv4_output(nif, src, 1, reply, (uint16_t)len);
    }
    // type == 0
    else if (hdr->type == 0)
    {
        if (hdr->code == 0 &&
            ntohs(hdr->id) == icmp_ping_expected_id &&
            ntohs(hdr->seq) == icmp_ping_expected_seq)
        {
            icmp_ping_reply_received = TRUE;
        }
    }
    else
    {
        return;
    }
}

int icmp_puts_request(
    netif_t *nif,
    uint32_t dst,
    uint16_t id,
    uint16_t seq)
{

    icmp_hdr_t new_icmp_hdr;

    new_icmp_hdr.type = 8;
    new_icmp_hdr.code = 0;
    new_icmp_hdr.id = htons(id);
    new_icmp_hdr.seq = htons(seq);

    new_icmp_hdr.checksum = 0;
    new_icmp_hdr.checksum = ipv4_checksum(&new_icmp_hdr, 8);

    icmp_ping_expected_id = id;
    icmp_ping_expected_seq = seq;
    icmp_ping_reply_received = FALSE;

    return ipv4_output(nif, dst, 1, &new_icmp_hdr, 8);
}

#pragma endregion