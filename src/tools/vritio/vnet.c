#include "tools/_virtio.h"

void *get_ring_buffer_addr(void)
{
    return (void *)tx_queue.storage;
}

struct virtio_queue_state rx_queue;
struct virtio_queue_state tx_queue;

uint16_t last_rx_used_idx = 0;
uint16_t last_tx_used_idx = 0;