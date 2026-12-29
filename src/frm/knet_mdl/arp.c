#include "frm/knet.h"
#include "manage/_nm.h"

#define KNET_ARP_CACHE_SIZE 10

typedef struct
{
    uint8_t is_valid;
    uint8_t ip[4];
    uint8_t mac[6];
} arp_cache_entry_t;

static arp_cache_entry_t knet_arp_cache[KNET_ARP_CACHE_SIZE];
static uint8_t knet_arp_next_entry;

static void knet_copy_bytes(uint8_t *dst, const uint8_t *src, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
    {
        dst[i] = src[i];
    }
}

static uint8_t knet_bytes_equal(const uint8_t *left, const uint8_t *right, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
    {
        if (left[i] != right[i])
        {
            return FALSE;
        }
    }
    return TRUE;
}

static void knet_arp_cache_update(const uint8_t ip[4], const uint8_t mac[6])
{
    if (ip == NULL || mac == NULL ||
        (ip[0] == 0 && ip[1] == 0 && ip[2] == 0 && ip[3] == 0))
    {
        return;
    }

    uint8_t slot = knet_arp_next_entry;
    uint8_t existing_slot = KNET_ARP_CACHE_SIZE;
    uint8_t free_slot = KNET_ARP_CACHE_SIZE;
    for (uint8_t i = 0; i < KNET_ARP_CACHE_SIZE; i++)
    {
        if (knet_arp_cache[i].is_valid &&
            knet_bytes_equal(knet_arp_cache[i].ip, ip, sizeof(knet_arp_cache[i].ip)))
        {
            existing_slot = i;
            break;
        }
        if (!knet_arp_cache[i].is_valid && free_slot == KNET_ARP_CACHE_SIZE)
        {
            free_slot = i;
        }
    }
    if (existing_slot != KNET_ARP_CACHE_SIZE)
    {
        slot = existing_slot;
    }
    else if (free_slot != KNET_ARP_CACHE_SIZE)
    {
        slot = free_slot;
    }

    knet_arp_cache[slot].is_valid = TRUE;
    knet_copy_bytes(knet_arp_cache[slot].ip, ip, sizeof(knet_arp_cache[slot].ip));
    knet_copy_bytes(knet_arp_cache[slot].mac, mac, sizeof(knet_arp_cache[slot].mac));
    knet_arp_next_entry = (uint8_t)((slot + 1) % KNET_ARP_CACHE_SIZE);
}

void knet_arp_input(const uint8_t *data, uint16_t len)
{
    if (data == NULL || len < sizeof(arp_packet_t))
    {
        return;
    }

    const arp_packet_t *request = (const arp_packet_t *)data;
    if (request->hardware_type[0] != 0x00 ||
        request->hardware_type[1] != 0x01 ||
        request->protocol_type[0] != 0x08 ||
        request->protocol_type[1] != 0x00 ||
        request->hardware_size != 6 ||
        request->protocol_size != 4)
    {
        return;
    }

    knet_arp_cache_update(request->sender_ip, request->sender_mac);

    if (request->operation[0] != 0x00 ||
        request->operation[1] != 0x01 ||
        !knet_bytes_equal(
            request->target_ip,
            (const uint8_t *)&knet_netif.ip_addr,
            sizeof(knet_netif.ip_addr)))
    {
        return;
    }

    arp_packet_t reply = {0};
    reply.hardware_type[1] = 0x01;
    reply.protocol_type[0] = 0x08;
    reply.protocol_type[1] = 0x00;
    reply.hardware_size = 6;
    reply.protocol_size = 4;
    reply.operation[1] = 0x02;
    if (!nm_get_mac_address(reply.sender_mac))
    {
        return;
    }
    knet_copy_bytes(
        reply.sender_ip,
        (const uint8_t *)&knet_netif.ip_addr,
        sizeof(reply.sender_ip));
    knet_copy_bytes(reply.target_mac, request->sender_mac, sizeof(reply.target_mac));
    knet_copy_bytes(reply.target_ip, request->sender_ip, sizeof(reply.target_ip));

    uint8_t target_mac[6];
    knet_copy_bytes(target_mac, request->sender_mac, sizeof(target_mac));
    nm_cap(target_mac, &reply, sizeof(reply), 0x0608);
}

uint8_t knet_arp_set_ipv4(const uint8_t ip[4])
{
    if (ip == NULL)
    {
        return FALSE;
    }

    knet_netif.ip_addr =
        (uint32_t)ip[0] |
        ((uint32_t)ip[1] << 8) |
        ((uint32_t)ip[2] << 16) |
        ((uint32_t)ip[3] << 24);
    return TRUE;
}

uint8_t knet_arp_lookup(const uint8_t ip[4], uint8_t mac[6])
{
    if (ip == NULL || mac == NULL)
    {
        return FALSE;
    }

    for (uint8_t i = 0; i < KNET_ARP_CACHE_SIZE; i++)
    {
        if (knet_arp_cache[i].is_valid &&
            knet_bytes_equal(knet_arp_cache[i].ip, ip, sizeof(knet_arp_cache[i].ip)))
        {
            knet_copy_bytes(mac, knet_arp_cache[i].mac, sizeof(knet_arp_cache[i].mac));
            return TRUE;
        }
    }

    return FALSE;
}

uint8_t knet_arp_request(const uint8_t target_ip[4])
{
    if (target_ip == NULL ||
        knet_bytes_equal(
            target_ip,
            (const uint8_t *)&knet_netif.ip_addr,
            sizeof(knet_netif.ip_addr)))
    {
        return FALSE;
    }

    for (uint8_t i = 0; i < KNET_ARP_CACHE_SIZE; i++)
    {
        if (knet_arp_cache[i].is_valid &&
            knet_bytes_equal(knet_arp_cache[i].ip, target_ip, sizeof(knet_arp_cache[i].ip)))
        {
            knet_arp_cache[i].is_valid = FALSE;
        }
    }

    arp_packet_t request = {0};
    uint8_t broadcast_mac[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    request.hardware_type[1] = 0x01;
    request.protocol_type[0] = 0x08;
    request.protocol_type[1] = 0x00;
    request.hardware_size = 6;
    request.protocol_size = 4;
    request.operation[1] = 0x01;
    if (!nm_get_mac_address(request.sender_mac))
    {
        return FALSE;
    }
    knet_copy_bytes(
        request.sender_ip,
        (const uint8_t *)&knet_netif.ip_addr,
        sizeof(request.sender_ip));
    knet_copy_bytes(request.target_ip, target_ip, sizeof(request.target_ip));

    nm_cap(broadcast_mac, &request, sizeof(request), 0x0608);
    return TRUE;
}
