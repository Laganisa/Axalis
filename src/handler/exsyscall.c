#include "_types.h"
#include "_defs.h"
#include "_macro.h"
#include "handler/_syscall.h"
#include "handler/_exsyscall.h"
#include "global/_io.h"
#include "manage/_pm.h"
#include "manage/_nm.h"
#include "manage/_lm.h"
#include "frm/knet.h"

extern pcb_t *current_proc;

#define NET_UDP_BUFFER_SIZE 512
#define NET_UDP_MAX_PAYLOAD (1500 - 20 - 8)

typedef struct
{
    uint8_t is_open;
    uint8_t mod;
    uint8_t has_packet;
    uint16_t local_port;
    uint32_t src_ip;
    uint16_t src_port;
    uint16_t packet_len;
    uint8_t packet[NET_UDP_BUFFER_SIZE];
} net_socket_t;

static net_socket_t net_sockets[MAX_PCB_SIZE][MAX_CONTROL_NUM];

static uint64_t net_irq_save(void)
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

static void net_irq_restore(uint64_t daif)
{
    __asm__ volatile(
        "msr daif, %0"
        :
        : "r"(daif)
        : "memory");
}

static uint8_t net_current_pid(uint8_t *pid_out)
{
    if (current_proc == NULL ||
        current_proc->id == 0 ||
        current_proc != &pm_object->PMv1_mem[current_proc->id] ||
        pm_object->is_alloc[current_proc->id - 1] == 0 ||
        current_proc->page_i == NULL)
    {
        return FALSE;
    }

    *pid_out = current_proc->id;
    return TRUE;
}

static uint8_t net_user_range_valid(uint64_t address, uint64_t len)
{
    uint64_t user_base = TEMP_MM_USER_BASE;
    uint64_t user_size = (uint64_t)INITIAL_PROC_SIZE << 10;
    uint64_t user_end = user_base + user_size;

    if (address < user_base || address > user_end)
    {
        return FALSE;
    }

    if (len > user_end - address)
    {
        return FALSE;
    }

    return TRUE;
}

static uint8_t net_copy_from_user(
    void *dst,
    uint64_t src,
    uint64_t len)
{
    if (dst == NULL || !net_user_range_valid(src, len))
    {
        return FALSE;
    }

    uint8_t *dst_bytes = (uint8_t *)dst;
    const uint8_t *src_bytes = (const uint8_t *)(uintptr_t)src;
    for (uint64_t i = 0; i < len; i++)
    {
        dst_bytes[i] = src_bytes[i];
    }

    return TRUE;
}

static uint8_t net_copy_to_user(
    uint64_t dst,
    const void *src,
    uint64_t len)
{
    if (src == NULL || !net_user_range_valid(dst, len))
    {
        return FALSE;
    }

    uint8_t *dst_bytes = (uint8_t *)(uintptr_t)dst;
    const uint8_t *src_bytes = (const uint8_t *)src;
    for (uint64_t i = 0; i < len; i++)
    {
        dst_bytes[i] = src_bytes[i];
    }

    return TRUE;
}

void net_syscall_close_process(uint8_t pid)
{
    if (pid == 0)
    {
        return;
    }

    uint64_t saved_daif = net_irq_save();
    for (uint8_t handle = 0; handle < MAX_CONTROL_NUM; handle++)
    {
        net_socket_t *socket = &net_sockets[pid][handle];
        if (socket->is_open)
        {
            port_close(&nm_connect, socket->local_port, 0);
            memset(socket, 0, sizeof(*socket));
        }
    }
    net_irq_restore(saved_daif);
}

void net_syscall_udp_receive(
    uint32_t src_ip,
    uint16_t src_port,
    uint16_t dst_port,
    const uint8_t *data,
    uint16_t len)
{
    if (data == NULL || len > NET_UDP_BUFFER_SIZE)
    {
        return;
    }

    uint64_t saved_daif = net_irq_save();
    for (uint16_t pid = 1; pid < MAX_PCB_SIZE; pid++)
    {
        for (uint8_t handle = 0; handle < MAX_CONTROL_NUM; handle++)
        {
            net_socket_t *socket = &net_sockets[pid][handle];
            if (!socket->is_open ||
                socket->mod != NET_UDP ||
                socket->local_port != dst_port ||
                socket->has_packet)
            {
                continue;
            }

            socket->src_ip = src_ip;
            socket->src_port = src_port;
            socket->packet_len = len;
            for (uint16_t i = 0; i < len; i++)
            {
                socket->packet[i] = data[i];
            }
            socket->has_packet = TRUE;
            net_irq_restore(saved_daif);
            return;
        }
    }
    net_irq_restore(saved_daif);
}

uint64_t sys_net_open(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 != NET_UDP ||
        arg2 == 0 ||
        arg2 > 0xFFFFU)
    {
        return (uint64_t)-1;
    }

    uint64_t saved_daif = net_irq_save();
    uint8_t handle = 0;
    while (handle < MAX_CONTROL_NUM &&
           net_sockets[pid][handle].is_open)
    {
        handle++;
    }

    if (handle >= MAX_CONTROL_NUM ||
        port_open(&nm_connect, (uint16_t)arg2, 0) != 0)
    {
        net_irq_restore(saved_daif);
        return (uint64_t)-1;
    }

    net_socket_t *socket = &net_sockets[pid][handle];
    memset(socket, 0, sizeof(*socket));
    socket->local_port = (uint16_t)arg2;
    socket->mod = NET_UDP;
    socket->is_open = TRUE;

    net_irq_restore(saved_daif);
    return handle;
}

uint64_t sys_net_close(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) || arg1 >= MAX_CONTROL_NUM)
    {
        return (uint64_t)-1;
    }

    uint8_t handle = (uint8_t)arg1;
    uint64_t saved_daif = net_irq_save();
    net_socket_t *socket = &net_sockets[pid][handle];
    if (!socket->is_open)
    {
        net_irq_restore(saved_daif);
        return (uint64_t)-1;
    }

    port_close(&nm_connect, socket->local_port, 0);
    memset(socket, 0, sizeof(*socket));
    net_irq_restore(saved_daif);
    return 0;
}

uint64_t sys_net_send(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 >= MAX_CONTROL_NUM ||
        arg2 > 0xFFFFFFFFULL ||
        arg3 == 0 ||
        arg3 > 0xFFFFU ||
        arg5 > NET_UDP_MAX_PAYLOAD ||
        !net_user_range_valid(arg4, arg5))
    {
        return (uint64_t)-1;
    }

    uint8_t handle = (uint8_t)arg1;
    net_socket_t *socket = &net_sockets[pid][handle];
    if (!socket->is_open || socket->mod != NET_UDP)
    {
        return (uint64_t)-1;
    }

    uint8_t payload[NET_UDP_MAX_PAYLOAD];
    if (!net_copy_from_user(payload, arg4, arg5))
    {
        return (uint64_t)-1;
    }

    if (udp_output(
            &knet_netif,
            (uint32_t)arg2,
            socket->local_port,
            (uint16_t)arg3,
            payload,
            (uint16_t)arg5) != 0)
    {
        return (uint64_t)-1;
    }

    return 0;
}

uint64_t sys_net_rece(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 >= MAX_CONTROL_NUM ||
        !net_user_range_valid(arg2, sizeof(uint32_t)) ||
        !net_user_range_valid(arg3, sizeof(uint16_t)) ||
        !net_user_range_valid(arg5, sizeof(uint16_t)))
    {
        return (uint64_t)-1;
    }

    uint8_t handle = (uint8_t)arg1;
    net_socket_t *socket = &net_sockets[pid][handle];
    if (!socket->is_open || socket->mod != NET_UDP)
    {
        return (uint64_t)-1;
    }

    uint16_t capacity;
    if (!net_copy_from_user(&capacity, arg5, sizeof(capacity)) ||
        !net_user_range_valid(arg4, capacity))
    {
        return (uint64_t)-1;
    }

    uint64_t saved_daif = net_irq_save();
    if (!socket->has_packet)
    {
        net_irq_restore(saved_daif);
        return 0;
    }

    if (capacity < socket->packet_len)
    {
        uint16_t required_len = socket->packet_len;
        uint8_t copied =
            net_copy_to_user(arg5, &required_len, sizeof(required_len));
        net_irq_restore(saved_daif);
        if (!copied)
        {
            return (uint64_t)-1;
        }
        return (uint64_t)-2;
    }

    uint32_t src_ip = socket->src_ip;
    uint16_t src_port = socket->src_port;
    uint16_t packet_len = socket->packet_len;

    if (!net_copy_to_user(arg4, socket->packet, packet_len) ||
        !net_copy_to_user(arg2, &src_ip, sizeof(src_ip)) ||
        !net_copy_to_user(arg3, &src_port, sizeof(src_port)) ||
        !net_copy_to_user(arg5, &packet_len, sizeof(packet_len)))
    {
        net_irq_restore(saved_daif);
        return (uint64_t)-1;
    }

    socket->has_packet = FALSE;
    socket->packet_len = 0;
    net_irq_restore(saved_daif);
    return 1;
}
