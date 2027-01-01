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

#define NM_TX_BUFFER_COUNT 4
#define NM_TX_WAIT_TIMEOUT 10000000U

static packet_buf_t nm_tx_buffers[NM_TX_BUFFER_COUNT];
static uint8_t nm_tx_busy[NM_TX_BUFFER_COUNT];
static uint32_t nm_tx_generation[NM_TX_BUFFER_COUNT];
static uint32_t nm_tx_completed_generation[NM_TX_BUFFER_COUNT];

#define VIRTIO_NET_F_MAC 5

static void nm_copy_bytes(uint8_t *dst, const uint8_t *src, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
    {
        dst[i] = src[i];
    }
}

static uint64_t nm_tx_irq_save(void)
{
    uint64_t daif;
    __asm__ volatile(
        "mrs %0, daif\n\t"
        "msr daifset, #2"
        : "=r"(daif)
        :
        : "memory");
    return daif;
}

static void nm_tx_irq_restore(uint64_t daif)
{
    __asm__ volatile(
        "msr daif, %0"
        :
        : "r"(daif)
        : "memory");
}

static void nm_tx_reap_locked(void)
{
    if (tx_queue.size == 0)
    {
        return;
    }

    while (last_tx_used_idx != tx_queue.used->idx)
    {
        virtio_mb();
        struct virtq_used_elem *elem =
            &tx_queue.used->ring[last_tx_used_idx % tx_queue.size];

        if (elem->id < NM_TX_BUFFER_COUNT)
        {
            uint16_t slot = (uint16_t)elem->id;
            if (nm_tx_busy[slot])
            {
                nm_tx_completed_generation[slot] =
                    nm_tx_generation[slot];
                nm_tx_busy[slot] = FALSE;
            }
        }

        last_tx_used_idx++;
    }
}

static uint8_t nm_tx_submit(
    uint8_t *dst,
    const void *data,
    uint16_t len,
    uint16_t type,
    uint16_t *slot_out,
    uint32_t *generation_out)
{
    if (dst == NULL || data == NULL || len == 0 ||
        len > sizeof(nm_tx_buffers[0].payload) ||
        tx_queue.desc == NULL || tx_queue.avail == NULL ||
        tx_queue.used == NULL || tx_queue.size == 0)
    {
        return FALSE;
    }

    uint16_t slot_count = tx_queue.size;
    if (slot_count > NM_TX_BUFFER_COUNT)
    {
        slot_count = NM_TX_BUFFER_COUNT;
    }

    uint32_t timeout = NM_TX_WAIT_TIMEOUT;
    while (timeout > 0)
    {
        timeout--;

        uint64_t saved_daif = nm_tx_irq_save();
        nm_tx_reap_locked();

        uint16_t slot = 0;
        while (slot < slot_count && nm_tx_busy[slot])
        {
            slot++;
        }

        if (slot < slot_count)
        {
            packet_buf_t *pkt = &nm_tx_buffers[slot];
            nm_tx_busy[slot] = TRUE;
            nm_tx_generation[slot]++;
            if (nm_tx_generation[slot] == 0)
            {
                nm_tx_generation[slot]++;
            }

            memset(&pkt->vhdr, 0, sizeof(pkt->vhdr));
            memcpy(pkt->eth.dst_mac, dst, sizeof(pkt->eth.dst_mac));
            nm_copy_bytes(
                pkt->eth.src_mac,
                nm_mac_addr,
                sizeof(nm_mac_addr));
            pkt->eth.ethertype = type;
            nm_copy_bytes(pkt->payload, data, len);

            uint32_t packet_size =
                sizeof(virtio_net_hdr_t) +
                sizeof(eth_frame_t) +
                len;

            VIRTIO_QUEUE_SEL = 1;
            tx_queue.desc[slot].addr = (uint64_t)(uintptr_t)pkt;
            tx_queue.desc[slot].len = packet_size;
            tx_queue.desc[slot].flags = 0;
            tx_queue.desc[slot].next = 0;

            uint16_t avail_idx = tx_queue.avail->idx;
            tx_queue.avail->ring[avail_idx % tx_queue.size] = slot;
            virtio_mb();
            tx_queue.avail->idx = avail_idx + 1;
            virtio_mb();
            VIRTIO_QUEUE_NOTIFY = 1;

            if (slot_out != NULL)
            {
                *slot_out = slot;
            }
            if (generation_out != NULL)
            {
                *generation_out = nm_tx_generation[slot];
            }

            nm_tx_irq_restore(saved_daif);
            return TRUE;
        }

        nm_tx_irq_restore(saved_daif);
    }

    return FALSE;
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

    memset(nm_tx_buffers, 0, sizeof(nm_tx_buffers));
    memset(nm_tx_busy, 0, sizeof(nm_tx_busy));
    memset(nm_tx_generation, 0, sizeof(nm_tx_generation));
    memset(
        nm_tx_completed_generation,
        0,
        sizeof(nm_tx_completed_generation));
    last_tx_used_idx = 0;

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
uint8_t nm_cap(uint8_t *dst, const void *data, uint16_t len, uint16_t type)
{
    if (!nm_tx_submit(dst, data, len, type, NULL, NULL))
    {
        puts("TX submission failed\n");
        return FALSE;
    }

    puts("TX QUEUED\n");
    return TRUE;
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

    uint16_t slot;
    uint32_t generation;
    if (!nm_tx_submit(dst, data, len, type, &slot, &generation))
    {
        puts("TX submission failed\n");
        return FALSE;
    }

    uint32_t timeout = NM_TX_WAIT_TIMEOUT;

    puts("Waiting for TX completion...\n");

    while (timeout > 0)
    {
        timeout--;
        uint64_t saved_daif = nm_tx_irq_save();
        nm_tx_reap_locked();
        uint8_t completed =
            nm_tx_completed_generation[slot] == generation;
        nm_tx_irq_restore(saved_daif);

        if (completed)
        {
            puts("TX SUCCESS\n");
            return TRUE;
        }
    }

    puts("TX completion timeout\n");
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
