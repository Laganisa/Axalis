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
#define NET_TCP_RX_BUFFER_SIZE TCP_RTX_BUF_SIZE

typedef struct
{
    uint8_t is_open;
    uint8_t has_packet;
    uint16_t local_port;
    uint32_t src_ip;
    uint16_t src_port;
    uint16_t packet_len;
    uint8_t packet[NET_UDP_BUFFER_SIZE];
} net_socket_t;

static net_socket_t net_sockets[MAX_PCB_SIZE][MAX_CONTROL_NUM];
static uint8_t tcp_owner_pid[TCP_MAX_CONN];
static uint8_t tcp_listener_fd[TCP_MAX_CONN];
static uint8_t tcp_fd[TCP_MAX_CONN];
static uint8_t tcp_peer_closed[TCP_MAX_CONN];
static uint8_t tcp_peer_error[TCP_MAX_CONN];
static uint16_t tcp_rx_len[TCP_MAX_CONN];
static uint8_t tcp_rx_buffer[TCP_MAX_CONN][NET_TCP_RX_BUFFER_SIZE];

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

static int net_allocate_fd(pcb_t *proc)
{
    for (uint8_t fd = 1; fd < MAX_CONTROL_NUM; fd++)
    {
        if (proc->control[fd].is_ctrl_alloc == 0)
        {
            return fd;
        }
    }

    return -1;
}

static void net_set_control(
    pcb_t *proc,
    uint8_t fd,
    uint8_t kind,
    uint8_t net_index,
    uint32_t value)
{
    ctrl_t *control = &proc->control[fd];
    memset(control, 0, sizeof(*control));
    control->is_ctrl_alloc = 1;
    control->is_file = FALSE;
    control->kind = kind;
    control->net_index = net_index;
    control->file_offset = value;
}

static void net_tcp_clear(uint8_t index)
{
    tcp_owner_pid[index] = 0;
    tcp_listener_fd[index] = CTRL_NET_INDEX_NONE;
    tcp_fd[index] = CTRL_NET_INDEX_NONE;
    tcp_peer_closed[index] = FALSE;
    tcp_peer_error[index] = FALSE;
    tcp_rx_len[index] = 0;
}

static uint8_t net_fd_is(
    uint8_t pid,
    uint8_t fd,
    uint8_t kind)
{
    if (fd == 0 || fd >= MAX_CONTROL_NUM)
    {
        return FALSE;
    }

    ctrl_t *control = &pm_object->PMv1_mem[pid].control[fd];
    return control->is_ctrl_alloc != 0 && control->kind == kind;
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

uint8_t net_syscall_tcp_new_connection(
    uint8_t index,
    uint16_t local_port)
{
    if (index >= TCP_MAX_CONN)
    {
        return FALSE;
    }

    for (uint16_t pid = 1; pid < MAX_PCB_SIZE; pid++)
    {
        for (uint8_t fd = 1; fd < MAX_CONTROL_NUM; fd++)
        {
            ctrl_t *control = &pm_object->PMv1_mem[pid].control[fd];
            if (control->is_ctrl_alloc != 0 &&
                control->kind == CTRL_KIND_TCP &&
                control->net_index == CTRL_NET_INDEX_LISTENING &&
                control->file_offset == local_port)
            {
                net_tcp_clear(index);
                tcp_owner_pid[index] = (uint8_t)pid;
                tcp_listener_fd[index] = fd;
                return TRUE;
            }
        }
    }

    return FALSE;
}

uint8_t net_syscall_tcp_receive(
    uint8_t index,
    const uint8_t *data,
    uint16_t len,
    uint8_t fin,
    uint16_t *accepted_len)
{
    if (index >= TCP_MAX_CONN ||
        accepted_len == NULL ||
        (data == NULL && len != 0))
    {
        return FALSE;
    }

    *accepted_len = 0;
    if (tcp_owner_pid[index] == 0)
    {
        return FALSE;
    }

    uint16_t available =
        NET_TCP_RX_BUFFER_SIZE - tcp_rx_len[index];
    if (len <= available)
    {
        for (uint16_t i = 0; i < len; i++)
        {
            tcp_rx_buffer[index][tcp_rx_len[index] + i] = data[i];
        }
        tcp_rx_len[index] += len;
        *accepted_len = len;
        if (fin)
        {
            tcp_peer_closed[index] = TRUE;
        }
    }

    return TRUE;
}

void net_syscall_tcp_error(uint8_t index)
{
    if (index >= TCP_MAX_CONN)
    {
        return;
    }

    if (tcp_owner_pid[index] != 0)
    {
        tcp_peer_error[index] = TRUE;
    }
}

static uint8_t net_syscall_close_fd(uint8_t pid, uint8_t fd)
{
    if (pid == 0 ||
        pid >= MAX_PCB_SIZE ||
        fd == 0 ||
        fd >= MAX_CONTROL_NUM)
    {
        return FALSE;
    }

    pcb_t *proc = &pm_object->PMv1_mem[pid];
    ctrl_t *control = &proc->control[fd];
    if (control->is_ctrl_alloc == 0)
    {
        return FALSE;
    }

    uint64_t saved_daif = net_irq_save();
    if (control->kind == CTRL_KIND_UDP)
    {
        uint8_t index = control->net_index;
        if (index >= MAX_CONTROL_NUM ||
            !net_sockets[pid][index].is_open)
        {
            net_irq_restore(saved_daif);
            return FALSE;
        }

        port_close(
            &nm_connect,
            net_sockets[pid][index].local_port,
            0);
        memset(&net_sockets[pid][index], 0, sizeof(net_sockets[pid][index]));
    }
    else if (control->kind == CTRL_KIND_TCP)
    {
        uint8_t index = control->net_index;
        if (index == CTRL_NET_INDEX_LISTENING)
        {
            uint16_t local_port = (uint16_t)control->file_offset;
            if (local_port == 0 ||
                tcp_unlisten(local_port) != 0)
            {
                net_irq_restore(saved_daif);
                return FALSE;
            }

            for (uint8_t conn = 0; conn < TCP_MAX_CONN; conn++)
            {
                if (tcp_owner_pid[conn] == pid &&
                    tcp_listener_fd[conn] == fd &&
                    tcp_fd[conn] == CTRL_NET_INDEX_NONE)
                {
                    tcp_reset_index(conn);
                    tcp_release_index(conn);
                    net_tcp_clear(conn);
                }
            }
        }
        else if (index < TCP_MAX_CONN)
        {
            const tcb_t *tcb = tcp_get_connection(index);
            if (tcb == NULL)
            {
                net_irq_restore(saved_daif);
                return FALSE;
            }

            if (tcb->state == TCP_ESTABLISHED ||
                tcb->state == TCP_CLOSE_WAIT)
            {
                if (tcp_close_index(index) != 0)
                {
                    net_irq_restore(saved_daif);
                    return FALSE;
                }
            }
            else if (tcb->state == TCP_SYN_SENT ||
                     tcb->state == TCP_SYN_RCVD)
            {
                tcp_reset_index(index);
            }

            tcp_release_index(index);
            net_tcp_clear(index);
        }
        else if (index != CTRL_NET_INDEX_NONE)
        {
            net_irq_restore(saved_daif);
            return FALSE;
        }
    }
    else
    {
        net_irq_restore(saved_daif);
        return FALSE;
    }

    memset(control, 0, sizeof(*control));
    net_irq_restore(saved_daif);
    return TRUE;
}

void net_syscall_close_process(uint8_t pid)
{
    if (pid == 0 || pid >= MAX_PCB_SIZE)
    {
        return;
    }

    for (uint8_t fd = 1; fd < MAX_CONTROL_NUM; fd++)
    {
        if (pm_object->PMv1_mem[pid].control[fd].is_ctrl_alloc != 0 &&
            (pm_object->PMv1_mem[pid].control[fd].kind == CTRL_KIND_UDP ||
             pm_object->PMv1_mem[pid].control[fd].kind == CTRL_KIND_TCP))
        {
            if (!net_syscall_close_fd(pid, fd))
            {
                uint64_t saved_daif = net_irq_save();
                ctrl_t *control =
                    &pm_object->PMv1_mem[pid].control[fd];
                if (control->kind == CTRL_KIND_UDP)
                {
                    uint8_t index = control->net_index;
                    if (index < MAX_CONTROL_NUM)
                    {
                        net_socket_t *socket = &net_sockets[pid][index];
                        if (socket->local_port != 0)
                        {
                            port_close(
                                &nm_connect,
                                socket->local_port,
                                0);
                        }
                        memset(socket, 0, sizeof(*socket));
                    }
                    memset(control, 0, sizeof(*control));
                }
                else if (control->kind == CTRL_KIND_TCP)
                {
                    if (control->net_index == CTRL_NET_INDEX_LISTENING)
                    {
                        tcp_unlisten((uint16_t)control->file_offset);
                        for (uint8_t index = 0;
                             index < TCP_MAX_CONN;
                             index++)
                        {
                            if (tcp_owner_pid[index] == pid &&
                                tcp_listener_fd[index] == fd &&
                                tcp_fd[index] == CTRL_NET_INDEX_NONE)
                            {
                                tcp_reset_index(index);
                                tcp_release_index(index);
                                net_tcp_clear(index);
                            }
                        }
                    }
                    else if (control->net_index < TCP_MAX_CONN)
                    {
                        uint8_t index = control->net_index;
                        tcp_reset_index(index);
                        tcp_release_index(index);
                        net_tcp_clear(index);
                    }
                    memset(control, 0, sizeof(*control));
                }
                net_irq_restore(saved_daif);
            }
        }
    }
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
        for (uint8_t fd = 1; fd < MAX_CONTROL_NUM; fd++)
        {
            if (!net_fd_is(pid, fd, CTRL_KIND_UDP))
            {
                continue;
            }

            uint8_t index =
                pm_object->PMv1_mem[pid].control[fd].net_index;
            if (index >= MAX_CONTROL_NUM)
            {
                continue;
            }

            net_socket_t *socket = &net_sockets[pid][index];
            if (!socket->is_open ||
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
        (arg1 != NET_UDP && arg1 != NET_TCP) ||
        arg2 > 0xFFFFU ||
        (arg1 == NET_UDP && arg2 == 0))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint64_t saved_daif = net_irq_save();
    pcb_t *proc = &pm_object->PMv1_mem[pid];
    int fd = net_allocate_fd(proc);
    if (fd < 0)
    {
        net_irq_restore(saved_daif);
        return (uint64_t)NET_RESULT_ERROR;
    }

    if (arg1 == NET_UDP)
    {
        uint8_t index = 0;
        while (index < MAX_CONTROL_NUM &&
               net_sockets[pid][index].is_open)
        {
            index++;
        }

        if (index >= MAX_CONTROL_NUM ||
            port_open(&nm_connect, (uint16_t)arg2, 0) != 0)
        {
            net_irq_restore(saved_daif);
            return (uint64_t)NET_RESULT_ERROR;
        }

        memset(&net_sockets[pid][index], 0, sizeof(net_sockets[pid][index]));
        net_sockets[pid][index].local_port = (uint16_t)arg2;
        net_sockets[pid][index].is_open = TRUE;
        net_set_control(
            proc,
            (uint8_t)fd,
            CTRL_KIND_UDP,
            index,
            0);
    }
    else
    {
        net_set_control(
            proc,
            (uint8_t)fd,
            CTRL_KIND_TCP,
            CTRL_NET_INDEX_NONE,
            (uint32_t)arg2);
    }

    net_irq_restore(saved_daif);
    return (uint64_t)fd;
}

uint64_t sys_net_close(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 == 0 ||
        arg1 >= MAX_CONTROL_NUM)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    if (!net_syscall_close_fd(pid, (uint8_t)arg1))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    return (uint64_t)NET_RESULT_SUCCESS;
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
        arg1 == 0 ||
        arg1 >= MAX_CONTROL_NUM)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    ctrl_t *control =
        &pm_object->PMv1_mem[pid].control[(uint8_t)arg1];
    if (control->is_ctrl_alloc == 0)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint8_t payload[NET_UDP_MAX_PAYLOAD];
    if (control->kind == CTRL_KIND_UDP)
    {
        uint8_t index = control->net_index;
        if (index >= MAX_CONTROL_NUM ||
            arg2 > 0xFFFFFFFFULL ||
            arg3 == 0 ||
            arg3 > 0xFFFFU ||
            arg5 > NET_UDP_MAX_PAYLOAD ||
            !net_user_range_valid(arg4, arg5))
        {
            return (uint64_t)NET_RESULT_ERROR;
        }

        net_socket_t *socket = &net_sockets[pid][index];
        if (!socket->is_open ||
            !net_copy_from_user(payload, arg4, arg5))
        {
            return (uint64_t)NET_RESULT_ERROR;
        }

        if (udp_output(
                &knet_netif,
                (uint32_t)arg2,
                socket->local_port,
                (uint16_t)arg3,
                payload,
                (uint16_t)arg5) != 0)
        {
            return (uint64_t)NET_RESULT_ERROR;
        }

        return (uint64_t)NET_RESULT_SUCCESS;
    }

    if (control->kind != CTRL_KIND_TCP ||
        arg2 != 0 ||
        arg3 != 0 ||
        arg5 == 0 ||
        arg5 > TCP_RTX_BUF_SIZE ||
        !net_user_range_valid(arg4, arg5))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint8_t index = control->net_index;
    if (index >= TCP_MAX_CONN ||
        tcp_owner_pid[index] != pid ||
        tcp_fd[index] != arg1)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    const tcb_t *tcb = tcp_get_connection(index);
    if (tcb == NULL || tcb->state != TCP_ESTABLISHED)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    if (tcb->snd_una != tcb->snd_nxt)
    {
        return (uint64_t)NET_TCP_SEND_BUSY;
    }

    if (!net_copy_from_user(payload, arg4, arg5))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    int send_result = tcp_send_index(index, payload, (uint16_t)arg5);
    if (send_result != 0)
    {
        if (send_result == TCP_SEND_BUSY)
        {
            return (uint64_t)NET_TCP_SEND_BUSY;
        }
        return (uint64_t)NET_RESULT_ERROR;
    }

    return (uint64_t)NET_RESULT_SUCCESS;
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
        arg1 == 0 ||
        arg1 >= MAX_CONTROL_NUM ||
        !net_user_range_valid(arg5, sizeof(uint16_t)))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    ctrl_t *control =
        &pm_object->PMv1_mem[pid].control[(uint8_t)arg1];
    if (control->is_ctrl_alloc == 0)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint16_t capacity;
    if (!net_copy_from_user(&capacity, arg5, sizeof(capacity)) ||
        capacity == 0 ||
        !net_user_range_valid(arg4, capacity))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    if (control->kind == CTRL_KIND_TCP)
    {
        if (arg2 != 0 ||
            arg3 != 0 ||
            control->net_index >= TCP_MAX_CONN)
        {
            return (uint64_t)NET_RESULT_ERROR;
        }

        uint8_t index = control->net_index;
        if (tcp_owner_pid[index] != pid ||
            tcp_fd[index] != arg1)
        {
            return (uint64_t)NET_RESULT_ERROR;
        }

        uint64_t saved_daif = net_irq_save();
        if (tcp_rx_len[index] != 0)
        {
            uint16_t copy_len = capacity;
            if (copy_len > tcp_rx_len[index])
            {
                copy_len = tcp_rx_len[index];
            }

            if (!net_copy_to_user(arg4, tcp_rx_buffer[index], copy_len) ||
                !net_copy_to_user(arg5, &copy_len, sizeof(copy_len)))
            {
                net_irq_restore(saved_daif);
                return (uint64_t)NET_RESULT_ERROR;
            }

            for (uint16_t i = copy_len; i < tcp_rx_len[index]; i++)
            {
                tcp_rx_buffer[index][i - copy_len] =
                    tcp_rx_buffer[index][i];
            }
            tcp_rx_len[index] -= copy_len;
            net_irq_restore(saved_daif);
            return (uint64_t)NET_RECEIVE_DATA;
        }

        uint16_t empty_len = 0;
        if (!net_copy_to_user(arg5, &empty_len, sizeof(empty_len)))
        {
            net_irq_restore(saved_daif);
            return (uint64_t)NET_RESULT_ERROR;
        }

        uint64_t result = NET_RECEIVE_EMPTY;
        if (tcp_peer_error[index])
        {
            result = NET_RESULT_ERROR;
        }
        else if (tcp_peer_closed[index])
        {
            result = NET_TCP_RECEIVE_CLOSED;
        }

        net_irq_restore(saved_daif);
        return result;
    }

    if (control->kind != CTRL_KIND_UDP ||
        !net_user_range_valid(arg2, sizeof(uint32_t)) ||
        !net_user_range_valid(arg3, sizeof(uint16_t)) ||
        control->net_index >= MAX_CONTROL_NUM)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    net_socket_t *socket =
        &net_sockets[pid][control->net_index];
    if (!socket->is_open)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint64_t saved_daif = net_irq_save();
    if (!socket->has_packet)
    {
        net_irq_restore(saved_daif);
        return (uint64_t)NET_RECEIVE_EMPTY;
    }

    if (capacity < socket->packet_len)
    {
        uint16_t required_len = socket->packet_len;
        uint8_t copied =
            net_copy_to_user(arg5, &required_len, sizeof(required_len));
        net_irq_restore(saved_daif);
        if (!copied)
        {
            return (uint64_t)NET_RESULT_ERROR;
        }
        return (uint64_t)NET_UDP_RECEIVE_BUFFER_SMALL;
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
        return (uint64_t)NET_RESULT_ERROR;
    }

    socket->has_packet = FALSE;
    socket->packet_len = 0;
    net_irq_restore(saved_daif);
    return (uint64_t)NET_RECEIVE_DATA;
}

uint64_t sys_net_state(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 == 0 ||
        arg1 >= MAX_CONTROL_NUM ||
        !net_fd_is(pid, (uint8_t)arg1, CTRL_KIND_TCP))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    ctrl_t *control =
        &pm_object->PMv1_mem[pid].control[(uint8_t)arg1];
    if (control->net_index == CTRL_NET_INDEX_LISTENING)
    {
        return TCP_LISTEN;
    }
    if (control->net_index == CTRL_NET_INDEX_NONE)
    {
        return TCP_CLOSED;
    }
    if (control->net_index >= TCP_MAX_CONN)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    const tcb_t *tcb = tcp_get_connection(control->net_index);
    if (tcb == NULL ||
        tcp_owner_pid[control->net_index] != pid ||
        tcp_fd[control->net_index] != arg1)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    return (uint64_t)tcb->state;
}

uint64_t sys_net_accept(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 == 0 ||
        arg1 >= MAX_CONTROL_NUM ||
        !net_fd_is(pid, (uint8_t)arg1, CTRL_KIND_TCP))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    ctrl_t *listener =
        &pm_object->PMv1_mem[pid].control[(uint8_t)arg1];
    if (listener->net_index != CTRL_NET_INDEX_LISTENING)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint64_t saved_daif = net_irq_save();
    for (uint8_t index = 0; index < TCP_MAX_CONN; index++)
    {
        if (tcp_owner_pid[index] != pid ||
            tcp_listener_fd[index] != arg1 ||
            tcp_fd[index] != CTRL_NET_INDEX_NONE)
        {
            continue;
        }

        const tcb_t *tcb = tcp_get_connection(index);
        if (tcb == NULL)
        {
            continue;
        }
        if (tcb->state == TCP_CLOSED)
        {
            tcp_release_index(index);
            net_tcp_clear(index);
            continue;
        }
        if (tcb->state != TCP_ESTABLISHED &&
            tcb->state != TCP_CLOSE_WAIT)
        {
            continue;
        }

        int fd = net_allocate_fd(&pm_object->PMv1_mem[pid]);
        if (fd < 0)
        {
            net_irq_restore(saved_daif);
            return (uint64_t)NET_RESULT_ERROR;
        }

        net_set_control(
            &pm_object->PMv1_mem[pid],
            (uint8_t)fd,
            CTRL_KIND_TCP,
            index,
            0);
        tcp_fd[index] = (uint8_t)fd;
        tcp_listener_fd[index] = CTRL_NET_INDEX_NONE;
        net_irq_restore(saved_daif);
        return (uint64_t)fd;
    }

    net_irq_restore(saved_daif);
    return (uint64_t)NET_ACCEPT_EMPTY;
}

uint64_t sys_net_listen(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 == 0 ||
        arg1 >= MAX_CONTROL_NUM ||
        !net_fd_is(pid, (uint8_t)arg1, CTRL_KIND_TCP))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    ctrl_t *control =
        &pm_object->PMv1_mem[pid].control[(uint8_t)arg1];
    if (control->net_index != CTRL_NET_INDEX_NONE ||
        control->file_offset == 0 ||
        control->file_offset > 0xFFFFU)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint64_t saved_daif = net_irq_save();
    if (tcp_listen((uint16_t)control->file_offset) != 0)
    {
        net_irq_restore(saved_daif);
        return (uint64_t)NET_RESULT_ERROR;
    }

    control->net_index = CTRL_NET_INDEX_LISTENING;
    net_irq_restore(saved_daif);
    return (uint64_t)NET_RESULT_SUCCESS;
}

uint64_t sys_net_connect(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5)
{
    uint8_t pid;
    if (!net_current_pid(&pid) ||
        arg1 == 0 ||
        arg1 >= MAX_CONTROL_NUM ||
        arg2 > 0xFFFFFFFFULL ||
        arg3 == 0 ||
        arg3 > 0xFFFFU ||
        !net_fd_is(pid, (uint8_t)arg1, CTRL_KIND_TCP))
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    ctrl_t *control =
        &pm_object->PMv1_mem[pid].control[(uint8_t)arg1];
    if (control->net_index != CTRL_NET_INDEX_NONE ||
        control->file_offset != 0)
    {
        return (uint64_t)NET_RESULT_ERROR;
    }

    uint64_t saved_daif = net_irq_save();
    int index = tcp_connect(
        &knet_netif,
        (uint32_t)arg2,
        (uint16_t)arg3);
    if (index < 0 || index >= TCP_MAX_CONN)
    {
        net_irq_restore(saved_daif);
        return (uint64_t)NET_RESULT_ERROR;
    }

    if (tcp_owner_pid[index] != 0 ||
        tcp_claim_index((uint8_t)index) != 0)
    {
        tcp_reset_index((uint8_t)index);
        net_irq_restore(saved_daif);
        return (uint64_t)NET_RESULT_ERROR;
    }

    net_tcp_clear((uint8_t)index);
    tcp_owner_pid[index] = pid;
    tcp_fd[index] = (uint8_t)arg1;
    control->net_index = (uint8_t)index;
    net_irq_restore(saved_daif);
    return (uint64_t)NET_RESULT_SUCCESS;
}
