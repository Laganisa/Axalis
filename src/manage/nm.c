#include "manage/_nm.h"
#include "global/_debug.h"
#include "global/_io.h"
#include "tools/_asm.h"
#include "tools/_virtio.h"
#include "frm/knet.h"

/*
    네트워크 송신 및 관리 함수가 있는 파일
*/

extern dcb_t nic_device;

static unsigned char rx_packet_buffer[10 + 2048];
static unsigned char rx_queue_storage[VIRTIO_QUEUE_STORAGE]
    __attribute__((aligned(4096)));
static unsigned char tx_queue_storage[VIRTIO_QUEUE_STORAGE]
    __attribute__((aligned(4096)));

static uint8_t nm_mac_addr[6];
static uint8_t nm_mac_is_set;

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
    nm_copy_bytes(knet_netif.mac, mac, sizeof(knet_netif.mac));
    nm_mac_is_set = TRUE;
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

uint8_t nm_get_mac_address(uint8_t mac[6])
{
    if (mac == NULL || !nm_mac_is_set)
    {
        return FALSE;
    }

    nm_copy_bytes(mac, nm_mac_addr, sizeof(nm_mac_addr));
    return TRUE;
}

static void nm_prepare_rx_buffer(void)
{
    VIRTIO_QUEUE_SEL = 0;

    rx_queue.desc[0].addr = (uint64_t)rx_packet_buffer;
    rx_queue.desc[0].len = sizeof(rx_packet_buffer);
    rx_queue.desc[0].flags = VIRTQ_DESC_F_WRITE;
    rx_queue.desc[0].next = 0;

    rx_queue.avail->flags = 0;
    rx_queue.avail->ring[rx_queue.avail->idx % VIRTIO_QUEUE_SIZE] = 0;

    virtio_mb();
    rx_queue.avail->idx++;
    virtio_mb();

    VIRTIO_QUEUE_NOTIFY = 0;
}

void nm_init(void)
{
    vq_init(g_virtio_net_base);
    if (!nm_init_device_mac(g_virtio_net_base))
    {
        full_stop();
    }

    vq_setup(g_virtio_net_base, 0, rx_queue_storage, &rx_queue);
    vq_setup(g_virtio_net_base, 1, tx_queue_storage, &tx_queue);

    for (int i = 0; i < DST_CACHE_SIZE; i++)
    {
        nm_connect.is_dst[i] = 0;
        for (int j = 0; j < 6; j++)
        {
            nm_connect.dst_buf[i][j] = 0;
        }
    }

    for (int i = 0; i < 6; i++)
    {
        nm_connect.dst_buf[0][i] = 0xFF;
    }

    nm_connect.is_dst[0] = 1;

    for (int i = 0; i < NETWORK_CACHE_SIZE; i++)
    {
        nm_connect.is_alloc[i] = 0;
        nm_connect.payload_len[i] = 0;
        nm_connect.payload_type[i] = 0;
    }

    for (int i = 0; i < NETWORK_PORT_SIZE; i++)
    {
        nm_connect.mmg_udp_port[i] = 0;
        nm_connect.mmg_tcp_port[i] = 0;
    }

    nm_connect.last_rx_id = 0;
    nm_connect.has_rx_packet = FALSE;

    queue_init(&(nm_connect.nmqueue), nm_connect.nmbuf, NETWORK_CACHE_SIZE);

    VIRTIO_STATUS |= VIRTIO_STATUS_DRIVER_OK;
    last_rx_used_idx = 0;
    nm_prepare_rx_buffer();
}

/*
    전송하는 함수
*/
void nm_cap(uint8_t *dst, const void *data, uint16_t len, uint16_t type)
{
    // enter("nm_cap");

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
    // enter("nm_discap");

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
        knet_arp_input(
            pkt->payload,
            (uint16_t)(elem->len - frame_header_size));
    }
    else if (elem->len >= frame_header_size &&
             pkt->eth.ethertype == 0x0008 &&
             elem->len - frame_header_size <= sizeof(pkt->payload))
    {
        ipv4_input(
            &knet_netif,
            pkt->payload,
            elem->len - frame_header_size);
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
