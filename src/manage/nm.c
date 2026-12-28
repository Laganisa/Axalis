#include "manage/_nm.h"
#include "global/_debug.h"
#include "global/_io.h"
#include "tools/_asm.h"
#include "tools/_virtio.h"

/*
    네트워크 송신 및 관리 함수가 있는 파일
*/

extern dcb_t nic_device;

static uint8_t nm_mac_addr[6];
static uint8_t nm_ipv4_addr[4];
static uint8_t nm_ipv4_is_set;
static arp_cache_entry_t nm_arp_cache[DST_CACHE_SIZE];
static uint8_t nm_arp_next_entry;

#define VIRTIO_NET_F_MAC 5

static void nm_copy_bytes(uint8_t *dst, const uint8_t *src, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
    {
        dst[i] = src[i];
    }
}

uint8_t nm_init_device_mac(uint64_t net_base)
{
    if (net_base == 0)
    {
        puts("VirtIO-net MMIO base is unavailable\n");
        return FALSE;
    }

    VIRTIO_HOST_FEATURES_SEL = 0;
    uint32_t host_features = VIRTIO_HOST_FEATURES;
    if ((host_features & (1U << VIRTIO_NET_F_MAC)) == 0)
    {
        puts("VirtIO-net does not offer the MAC feature\n");
        return FALSE;
    }

    VIRTIO_GUEST_FEATURES_SEL = 0;
    VIRTIO_GUEST_FEATURES = 1U << VIRTIO_NET_F_MAC;

    uint32_t mac_low = virtio_mmio_read_config32(net_base, 0);
    uint32_t mac_high = virtio_mmio_read_config32(net_base, 4);
    uint8_t mac[6] = {
        (uint8_t)mac_low,
        (uint8_t)(mac_low >> 8),
        (uint8_t)(mac_low >> 16),
        (uint8_t)(mac_low >> 24),
        (uint8_t)mac_high,
        (uint8_t)(mac_high >> 8)};

    uint8_t all_zero = TRUE;
    for (uint8_t i = 0; i < sizeof(mac); i++)
    {
        if (mac[i] != 0)
        {
            all_zero = FALSE;
            break;
        }
    }

    if (all_zero || (mac[0] & 1U) != 0)
    {
        puts("VirtIO-net returned an invalid unicast MAC address\n");
        return FALSE;
    }

    nm_copy_bytes(nm_mac_addr, mac, sizeof(nm_mac_addr));
    puts("VirtIO-net MAC: ");
    for (uint8_t i = 0; i < sizeof(nm_mac_addr); i++)
    {
        if (i != 0)
        {
            puts(":");
        }
        put_hex2(nm_mac_addr[i]);
    }
    puts("\n");
    return TRUE;
}

static uint8_t nm_bytes_equal(
    const uint8_t *left,
    const uint8_t *right,
    uint32_t len)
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

// ARP 코드가 들어갈 자리
#pragma region arp

static void nm_arp_cache_update(const uint8_t ip[4], const uint8_t mac[6])
{
    if (ip == NULL || mac == NULL ||
        (ip[0] == 0 && ip[1] == 0 && ip[2] == 0 && ip[3] == 0))
    {
        return;
    }

    uint8_t slot = nm_arp_next_entry;
    uint8_t existing_slot = DST_CACHE_SIZE;
    uint8_t free_slot = DST_CACHE_SIZE;
    for (uint8_t i = 0; i < DST_CACHE_SIZE; i++)
    {
        if (nm_arp_cache[i].is_valid &&
            nm_bytes_equal(nm_arp_cache[i].ip, ip, sizeof(nm_arp_cache[i].ip)))
        {
            existing_slot = i;
            break;
        }
        if (!nm_arp_cache[i].is_valid && free_slot == DST_CACHE_SIZE)
        {
            free_slot = i;
        }
    }
    if (existing_slot != DST_CACHE_SIZE)
    {
        slot = existing_slot;
    }
    else if (free_slot != DST_CACHE_SIZE)
    {
        slot = free_slot;
    }

    nm_arp_cache[slot].is_valid = 1;
    nm_copy_bytes(nm_arp_cache[slot].ip, ip, sizeof(nm_arp_cache[slot].ip));
    nm_copy_bytes(nm_arp_cache[slot].mac, mac, sizeof(nm_arp_cache[slot].mac));
    nm_arp_next_entry = (uint8_t)((slot + 1) % DST_CACHE_SIZE);
}

static void nm_arp_receive(const uint8_t *data, uint16_t len)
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

    nm_arp_cache_update(request->sender_ip, request->sender_mac);

    if (request->operation[0] != 0x00 ||
        request->operation[1] != 0x01 ||
        !nm_ipv4_is_set ||
        !nm_bytes_equal(request->target_ip, nm_ipv4_addr, sizeof(nm_ipv4_addr)))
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
    nm_copy_bytes(reply.sender_mac, nm_mac_addr, sizeof(reply.sender_mac));
    nm_copy_bytes(reply.sender_ip, nm_ipv4_addr, sizeof(reply.sender_ip));
    nm_copy_bytes(reply.target_mac, request->sender_mac, sizeof(reply.target_mac));
    nm_copy_bytes(reply.target_ip, request->sender_ip, sizeof(reply.target_ip));

    uint8_t target_mac[6];
    nm_copy_bytes(target_mac, request->sender_mac, sizeof(target_mac));
    nm_cap(target_mac, &reply, sizeof(reply), 0x0608);
}

uint8_t nm_arp_set_ipv4(const uint8_t ip[4])
{
    if (ip == NULL)
    {
        return FALSE;
    }

    nm_copy_bytes(nm_ipv4_addr, ip, sizeof(nm_ipv4_addr));
    nm_ipv4_is_set = 1;
    return TRUE;
}

uint8_t nm_arp_lookup(const uint8_t ip[4], uint8_t mac[6])
{
    if (ip == NULL || mac == NULL)
    {
        return FALSE;
    }

    for (uint8_t i = 0; i < DST_CACHE_SIZE; i++)
    {
        if (nm_arp_cache[i].is_valid &&
            nm_bytes_equal(nm_arp_cache[i].ip, ip, sizeof(nm_arp_cache[i].ip)))
        {
            nm_copy_bytes(mac, nm_arp_cache[i].mac, sizeof(nm_arp_cache[i].mac));
            return TRUE;
        }
    }

    return FALSE;
}

uint8_t nm_arp_request(const uint8_t target_ip[4])
{
    if (!nm_ipv4_is_set || target_ip == NULL ||
        nm_bytes_equal(target_ip, nm_ipv4_addr, sizeof(nm_ipv4_addr)))
    {
        return FALSE;
    }

    for (uint8_t i = 0; i < DST_CACHE_SIZE; i++)
    {
        if (nm_arp_cache[i].is_valid &&
            nm_bytes_equal(nm_arp_cache[i].ip, target_ip, sizeof(nm_arp_cache[i].ip)))
        {
            nm_arp_cache[i].is_valid = FALSE;
        }
    }

    arp_packet_t request = {0};
    uint8_t broadcast_mac[6] =
        {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    request.hardware_type[1] = 0x01;
    request.protocol_type[0] = 0x08;
    request.protocol_type[1] = 0x00;
    request.hardware_size = 6;
    request.protocol_size = 4;
    request.operation[1] = 0x01;
    nm_copy_bytes(request.sender_mac, nm_mac_addr, sizeof(request.sender_mac));
    nm_copy_bytes(request.sender_ip, nm_ipv4_addr, sizeof(request.sender_ip));
    nm_copy_bytes(request.target_ip, target_ip, sizeof(request.target_ip));

    nm_cap(broadcast_mac, &request, sizeof(request), 0x0608);
    return TRUE;
}

#pragma endregion

/*
    전송하는 함수
*/
void nm_cap(uint8_t *dst, const void *data, uint16_t len, uint16_t type)
{
    enter("nm_cap");

    static packet_buf_t pkt;

    // VirtIO Header 초기화
    memset(&pkt.vhdr, 0, sizeof(pkt.vhdr));

    // Destination MAC
    memcpy(pkt.eth.dst_mac, dst, 6);

    // Source MAC
    nm_copy_bytes(pkt.eth.src_mac, nm_mac_addr, sizeof(nm_mac_addr));

    // EtherType
    pkt.eth.ethertype = type;

    // Payload
    nm_copy_bytes(pkt.payload, (const uint8_t *)data, len);

    uint32_t packet_size =
        sizeof(virtio_net_hdr_t) +
        sizeof(eth_frame_t) +
        len;

    // TX Queue
    VIRTIO_QUEUE_SEL = 1;

    tx_queue.desc[0].addr = (uint64_t)&pkt;
    tx_queue.desc[0].len = packet_size;
    tx_queue.desc[0].flags = 0;
    tx_queue.desc[0].next = 0;

    tx_queue.avail->flags = 0;
    tx_queue.avail->ring[tx_queue.avail->idx % VIRTIO_QUEUE_SIZE] = 0;

    virtio_mb();

    tx_queue.avail->idx++;

    virtio_mb();

    VIRTIO_QUEUE_NOTIFY = 1;

    puts("TX COMPLETE\n");
}

uint8_t nm_send(uint8_t id, const void *data, uint16_t len, uint16_t type)
{
    if (id >= DST_CACHE_SIZE || data == NULL || len == 0 ||
        len > sizeof(((packet_buf_t *)0)->payload))
    {
        return FALSE;
    }

    for (int i = 0; i < 6; i++)
    {
        put_hex2(*nm_connect.dst_buf[id]);
    }

    uint8_t *dst = nm_connect.dst_buf[id];
    if (nm_connect.is_dst[id] == 0)
    {
        return FALSE;
    }

    nm_cap(dst, data, len, type);

    int timeout = 10000000;

    puts("Waiting for TX completion...\n");

    while (timeout--)
    {
        if (tx_queue.used->idx != last_tx_used_idx)
        {
            puts("TX SUCCESS\n");
            last_tx_used_idx++;
            return TRUE;
        }
    }

    return FALSE;
}

extern unsigned char rx_packet_buffer[10 + 2048];

static void nm_requeue_rx_descriptor(struct virtq_used_elem *elem)
{
    rx_queue.avail->ring[rx_queue.avail->idx % VIRTIO_QUEUE_SIZE] = elem->id;
    virtio_mb();
    rx_queue.avail->idx++;
    virtio_mb();
    VIRTIO_QUEUE_NOTIFY = 0;
    last_rx_used_idx++;
}

uint64_t nm_discap()
{
    enter("nm_discap");

    /* 네트워크에서 받은 패킷을 Network Manager로 전달 */
    if (rx_queue.used->idx == last_rx_used_idx)
    {
        return 0;
    }

    puts("RX SUCCESS\n");

    struct virtq_used_elem *elem =
        &rx_queue.used->ring[last_rx_used_idx % VIRTIO_QUEUE_SIZE];

    packet_buf_t *pkt =
        (packet_buf_t *)rx_packet_buffer;

    uint32_t frame_header_size =
        sizeof(virtio_net_hdr_t) + sizeof(eth_frame_t);
    if (elem->len >= frame_header_size &&
        pkt->eth.ethertype == 0x0608 &&
        elem->len - frame_header_size <= sizeof(pkt->payload))
    {
        nm_arp_receive(
            pkt->payload,
            (uint16_t)(elem->len - frame_header_size));
    }

    int16_t id = -1;

    for (int i = 0; i < NETWORK_CACHE_SIZE; i++)
    {
        if (nm_connect.is_alloc[i] == 0)
        {
            nm_connect.is_alloc[i] = 1;
            id = i;
            break;
        }
    }

    if (id == -1)
    {
        if (nm_connect.nmqueue.empty(&(nm_connect.nmqueue)))
        {
            nm_requeue_rx_descriptor(elem);
            return 0;
        }

        uint8_t oldest_id = nm_connect.nmqueue.pop(&(nm_connect.nmqueue));
        if (oldest_id >= NETWORK_CACHE_SIZE)
        {
            nm_requeue_rx_descriptor(elem);
            return 0;
        }

        nm_connect.is_alloc[oldest_id] = 0;
        id = oldest_id;
        nm_connect.is_alloc[id] = 1;
    }

    uint8_t now_pkt = (uint8_t)id;

    uint32_t payload_len = 0;
    if (elem->len >= frame_header_size)
    {
        payload_len = elem->len - frame_header_size;
        if (payload_len > sizeof(pkt->payload))
        {
            payload_len = sizeof(pkt->payload);
        }
    }

    memcpy(nm_connect.payload_buf[now_pkt], pkt->payload, payload_len);
    nm_connect.payload_len[now_pkt] = (uint16_t)payload_len;
    nm_connect.payload_type[now_pkt] = __builtin_bswap16(pkt->eth.ethertype);
    memcpy(nm_connect.payload_src_mac[now_pkt], pkt->eth.src_mac, sizeof(pkt->eth.src_mac));
    memcpy(nm_connect.payload_dst_mac[now_pkt], pkt->eth.dst_mac, sizeof(pkt->eth.dst_mac));
    nm_connect.nmqueue.push(&(nm_connect.nmqueue), now_pkt);
    nm_connect.last_rx_id = now_pkt;
    nm_connect.has_rx_packet = TRUE;

    nm_requeue_rx_descriptor(elem);

    return 1;
}
