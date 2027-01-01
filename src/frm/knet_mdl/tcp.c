#include "frm/knet.h"
#include "manage/_nm.h"
#include "_macro.h"
#include "global/_io.h"
#include "tools/_asm.h"

extern uint64_t system_tick;

static inline uint32_t
tcp_htonl(uint32_t value)
{
    return __builtin_bswap32(value);
}

static inline uint32_t tcp_ntohl(uint32_t value)
{
    return __builtin_bswap32(value);
}

uint16_t tcp_checksum(uint32_t src_ip, uint32_t dst_ip, const void *seg, uint16_t len)
{
    const uint8_t *data = (const uint8_t *)seg;
    uint32_t src = tcp_ntohl(src_ip);
    uint32_t dst = tcp_ntohl(dst_ip);
    uint32_t sum = 0;
    uint16_t i;

    /* IPv4 pseudo header */
    sum += (uint16_t)(src >> 16);
    sum += (uint16_t)(src & 0xFFFF);

    sum += (uint16_t)(dst >> 16);
    sum += (uint16_t)(dst & 0xFFFF);

    sum += 6;
    sum += len;

    /* TCP segment */
    for (i = 0; i + 1 < len; i += 2)
    {
        sum += ((uint16_t)data[i] << 8) | data[i + 1];
    }

    if (len & 1)
    {
        sum += (uint16_t)data[len - 1] << 8;
    }

    while (sum >> 16)
    {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return htons((uint16_t)~sum);
}

static tcb_t tcp_conns[TCP_MAX_CONN];

static uint8_t tcp_connection_index(const tcb_t *tcb)
{
    return (uint8_t)(tcb - tcp_conns);
}

static tcb_t *tcp_find(
    uint32_t remote_ip,
    uint16_t remote_port,
    uint16_t local_port)
{
    for (uint8_t i = 0; i < TCP_MAX_CONN; i++)
    {
        tcb_t *tcb = &tcp_conns[i];
        if (tcb->state != TCP_CLOSED &&
            tcb->remote_ip == remote_ip &&
            tcb->remote_port == remote_port &&
            tcb->local_port == local_port)
        {
            return tcb;
        }
    }

    return NULL;
}

static tcb_t *tcp_alloc(void)
{
    for (uint8_t i = 0; i < TCP_MAX_CONN; i++)
    {
        tcb_t *tcb = &tcp_conns[i];
        if (tcb->state == TCP_CLOSED &&
            !tcb->syscall_owned)
        {
            memset(tcb, 0, sizeof(*tcb));
            return tcb;
        }
    }

    return NULL;
}

static int tcp_send_reliable(
    netif_t *nif,
    tcb_t *tcb,
    uint8_t flags,
    const void *data,
    uint16_t len);

int tcp_listen(uint16_t port)
{
    if (port == 0)
    {
        return -1;
    }

    return port_open(&nm_connect, port, 1);
}

int tcp_unlisten(uint16_t port)
{
    if (port == 0)
    {
        return -1;
    }

    return port_close(&nm_connect, port, 1);
}

static void tcp_syn_sent(
    netif_t *nif, tcb_t *tcb,
    uint32_t seq,
    uint32_t ack, uint8_t flags)
{

    if ((flags & TCP_ACK) &&
        ack != tcb->snd_nxt)
    {
        return;
    }

    if (flags & TCP_RST)
    {
        if (flags & TCP_ACK)
        {
            if (tcb->syscall_owned)
            {
                net_syscall_tcp_error(tcp_connection_index(tcb));
            }
            tcb->state = TCP_CLOSED;
            puts("refused\n");
        }
        return;
    }

    if (!(flags & TCP_SYN) ||
        !(flags & TCP_ACK))
    {
        return;
    }

    tcb->rcv_nxt = seq + 1;
    if (tcp_send(nif, tcb, TCP_ACK, NULL, 0) != 0)
    {
        return;
    }

    tcb->snd_una = ack;
    tcb->state = TCP_ESTABLISHED;
}

int tcp_connect(
    netif_t *nif,
    uint32_t dst_ip,
    uint16_t dst_port)
{

    if (nif == NULL || dst_port == 0)
    {
        return -1;
    }

    static uint16_t next_port = 49152;

    uint16_t local_port = next_port;
    next_port++;

    if (next_port == 0)
    {
        next_port = 49152;
    }

    tcb_t *tcb = tcp_alloc();

    if (tcb == NULL)
    {
        return -1;
    }
    tcb->remote_ip = dst_ip;
    tcb->remote_port = dst_port;
    tcb->local_port = local_port;
    tcb->iss = 1000;
    tcb->snd_una = tcb->iss;
    tcb->snd_nxt = tcb->iss + 1;
    tcb->rcv_nxt = 0;
    tcb->state = TCP_SYN_SENT;

    if (tcp_send_reliable(nif, tcb, TCP_SYN, NULL, 0) != 0)
    {
        memset(tcb, 0, sizeof(*tcb));
        return -1;
    }

    return (int)(tcb - tcp_conns);
}

static int tcp_send_reliable(
    netif_t *nif,
    tcb_t *tcb,
    uint8_t flags,
    const void *data,
    uint16_t len)
{
    if (tcb == NULL ||
        len > sizeof(tcb->rtx_buf) ||
        (data == NULL && len != 0))
    {
        return -1;
    }

    if (len > 0)
    {
        memcpy(tcb->rtx_buf, data, len);
    }

    const void *send_data = data;
    if (len > 0)
    {
        send_data = tcb->rtx_buf;
    }

    if (tcp_send(nif, tcb, flags, send_data, len) != 0)
    {
        return -1;
    }

    tcb->rtx_nif = nif;
    tcb->rtx_flags = flags;
    tcb->rtx_len = len;
    tcb->rtx_seq = tcb->snd_nxt;
    tcb->rtx_tick = system_tick;
    tcb->rtx_count = 0;
    return 0;
}

static void tcp_established(
    netif_t *nif,
    tcb_t *tcb,
    uint32_t seq,
    uint32_t ack,
    uint8_t flags,
    const uint8_t *data,
    uint16_t data_len)
{
    if (flags & TCP_RST)
    {
        if (tcb->syscall_owned)
        {
            net_syscall_tcp_error(tcp_connection_index(tcb));
        }
        tcb->state = TCP_CLOSED;
        return;
    }
    if (!(flags & TCP_ACK))
    {
        return;
    }
    if (ack > tcb->snd_una && ack <= tcb->snd_nxt)
    {
        tcb->snd_una = ack;
    }

    if (data_len == 0 && !(flags & TCP_FIN))
    {
        return;
    }
    if (seq != tcb->rcv_nxt)
    {
        tcp_send(nif, tcb, TCP_ACK, NULL, 0);
        return;
    }

    if (tcb->syscall_owned)
    {
        uint16_t accepted_len = 0;
        uint8_t handled = net_syscall_tcp_receive(
            tcp_connection_index(tcb),
            data,
            data_len,
            flags & TCP_FIN,
            &accepted_len);
        if (handled)
        {
            if (accepted_len != data_len)
            {
                return;
            }

            tcb->rcv_nxt += accepted_len;
            if (flags & TCP_FIN)
            {
                tcb->rcv_nxt++;
                tcb->state = TCP_CLOSE_WAIT;
            }
            tcp_send(nif, tcb, TCP_ACK, NULL, 0);
            return;
        }
    }

    if (tcb->snd_una != tcb->snd_nxt)
    {
        return;
    }

    uint8_t out = TCP_ACK;
    uint32_t used = data_len;
    tcp_state_t next_state = tcb->state;

    if (data_len > 0)
    {
        out |= TCP_PSH;
    }

    if (flags & TCP_FIN)
    {
        out |= TCP_FIN;
        used += 1;
        next_state = TCP_LAST_ACK;
    }

    if (tcp_send_reliable(nif, tcb, out, data, data_len) != 0)
    {
        return;
    }

    tcb->rcv_nxt += used;
    tcb->snd_nxt += used;
    tcb->state = next_state;
}

int tcp_close(netif_t *nif, tcb_t *tcb)
{
    if (nif == NULL || tcb == NULL)
    {
        return -1;
    }

    uint64_t saved_daif;
    __asm__ volatile(
        "mrs %0, daif\n\t"
        "msr daifset, #2"
        : "=r"(saved_daif)
        :
        : "memory");

    int result = -1;
    if ((tcb->state == TCP_ESTABLISHED ||
         tcb->state == TCP_CLOSE_WAIT) &&
        tcb->snd_una == tcb->snd_nxt)
    {
        tcp_state_t next_state = TCP_FIN_WAIT_1;
        if (tcb->state == TCP_CLOSE_WAIT)
        {
            next_state = TCP_LAST_ACK;
        }

        if (tcp_send_reliable(
                nif,
                tcb,
                TCP_FIN | TCP_ACK,
                NULL,
                0) == 0)
        {
            tcb->snd_nxt += 1;
            tcb->state = next_state;
            result = 0;
        }
    }

    __asm__ volatile(
        "msr daif, %0"
        :
        : "r"(saved_daif)
        : "memory");
    return result;
}

static void tcp_closing_input(
    netif_t *nif,
    tcb_t *tcb,
    uint32_t seq,
    uint32_t ack,
    uint8_t flags,
    const uint8_t *data,
    uint16_t data_len)
{
    (void)data;

    if (flags & TCP_RST)
    {
        tcb->state = TCP_CLOSED;
        return;
    }

    if ((flags & TCP_ACK) &&
        ack == tcb->snd_nxt)
    {
        tcb->snd_una = ack;

        if (tcb->state == TCP_FIN_WAIT_1)
        {
            tcb->state = TCP_FIN_WAIT_2;
        }
        else if (tcb->state == TCP_CLOSING)
        {
            tcb->state = TCP_TIME_WAIT;
            tcb->rtx_tick = system_tick;
        }
    }

    if ((tcb->state == TCP_FIN_WAIT_1 ||
         tcb->state == TCP_FIN_WAIT_2) &&
        data_len > 0 &&
        seq == tcb->rcv_nxt)
    {
        tcb->rcv_nxt += data_len;
        tcp_send(nif, tcb, TCP_ACK, NULL, 0);
    }

    if ((flags & TCP_FIN) &&
        seq + data_len == tcb->rcv_nxt)
    {
        tcb->rcv_nxt += 1;
        tcp_send(nif, tcb, TCP_ACK, NULL, 0);

        if (tcb->state == TCP_FIN_WAIT_1)
        {
            tcb->state = TCP_CLOSING;
        }
        else if (tcb->state == TCP_FIN_WAIT_2)
        {
            tcb->state = TCP_TIME_WAIT;
            tcb->rtx_tick = system_tick;
        }
    }
    else if (tcb->state == TCP_TIME_WAIT &&
             (flags & TCP_FIN) &&
             seq + data_len + 1 == tcb->rcv_nxt)
    {
        tcp_send(nif, tcb, TCP_ACK, NULL, 0);
        tcb->rtx_tick = system_tick;
    }
}

int tcp_close_index(uint8_t idx)
{

    if (idx >= TCP_MAX_CONN)
    {
        return -1;
    }

    tcb_t *tcb = &tcp_conns[idx];

    return tcp_close(tcb->rtx_nif, tcb);
}

int tcp_send_index(uint8_t idx, const void *data, uint16_t len)
{
    if (idx >= TCP_MAX_CONN || data == NULL || len == 0 ||
        len > TCP_RTX_BUF_SIZE)
    {
        return -1;
    }

    tcb_t *tcb = &tcp_conns[idx];
    netif_t *nif = tcb->rtx_nif;
    if (tcb->state != TCP_ESTABLISHED || nif == NULL ||
        nif->mtu < 40 || (uint32_t)len + 40 > nif->mtu)
    {
        return -1;
    }

    if (tcb->snd_una != tcb->snd_nxt)
    {
        return TCP_SEND_BUSY;
    }

    if (tcp_send_reliable(
            nif,
            tcb,
            TCP_ACK | TCP_PSH,
            data,
            len) != 0)
    {
        return -1;
    }
    tcb->snd_nxt += len;
    return 0;
}

int tcp_reset_index(uint8_t idx)
{
    if (idx >= TCP_MAX_CONN)
    {
        return -1;
    }

    tcb_t *tcb = &tcp_conns[idx];
    if (tcb->state == TCP_CLOSED || tcb->rtx_nif == NULL)
    {
        return -1;
    }

    tcp_send(tcb->rtx_nif, tcb, TCP_RST | TCP_ACK, NULL, 0);
    memset(tcb, 0, sizeof(*tcb));
    return 0;
}

int tcp_claim_index(uint8_t idx)
{
    if (idx >= TCP_MAX_CONN ||
        tcp_conns[idx].state == TCP_CLOSED ||
        tcp_conns[idx].syscall_owned)
    {
        return -1;
    }

    tcp_conns[idx].syscall_owned = TRUE;
    return 0;
}

int tcp_release_index(uint8_t idx)
{
    if (idx >= TCP_MAX_CONN)
    {
        return -1;
    }

    tcb_t *tcb = &tcp_conns[idx];
    tcb->syscall_owned = FALSE;
    if (tcb->state == TCP_CLOSED)
    {
        memset(tcb, 0, sizeof(*tcb));
    }
    return 0;
}

const tcb_t *tcp_get_connection(uint8_t idx)
{
    if (idx >= TCP_MAX_CONN)
    {
        return NULL;
    }

    return &tcp_conns[idx];
}

static void tcp_last_ack(
    tcb_t *tcb,
    uint32_t ack,
    uint8_t flags)
{
    if (flags & TCP_RST)
    {
        tcb->state = TCP_CLOSED;
        return;
    }

    if (!(flags & TCP_ACK))
    {
        return;
    }

    if (ack != tcb->snd_nxt)
    {
        return;
    }

    tcb->state = TCP_CLOSED;
    tcb->snd_una = ack;
}

static void tcp_send_rst(
    netif_t *nif,
    uint32_t remote_ip,
    uint16_t remote_port,
    uint16_t local_port,
    uint32_t seq,
    uint32_t ack,
    uint8_t flags,
    uint16_t data_len)
{
    tcp_hdr_t reset = {0};
    uint8_t reset_flags;

    if (flags & TCP_ACK)
    {
        reset.seq = tcp_htonl(ack);
        reset_flags = TCP_RST;
    }
    else
    {
        uint32_t next_seq = seq + data_len;
        if (flags & TCP_SYN)
        {
            next_seq++;
        }
        if (flags & TCP_FIN)
        {
            next_seq++;
        }

        reset.ack = tcp_htonl(next_seq);
        reset_flags = TCP_RST | TCP_ACK;
    }

    reset.src_port = htons(local_port);
    reset.dst_port = htons(remote_port);
    reset.data_off = 5 << 4;
    reset.flag = reset_flags;
    reset.checksum = tcp_checksum(
        nif->ip_addr,
        remote_ip,
        &reset,
        sizeof(reset));

    (void)ipv4_output(
        nif,
        remote_ip,
        6,
        &reset,
        sizeof(reset));
}

void tcp_timer(uint64_t now)
{
    for (uint8_t i = 0; i < TCP_MAX_CONN; i++)
    {
        tcb_t *tcb = &tcp_conns[i];

        if (tcb->state == TCP_TIME_WAIT)
        {
            if (now - tcb->rtx_tick >= 10)
            {
                tcb->state = TCP_CLOSED;
            }
        }

        if (tcb->state == TCP_CLOSED)
        {
            continue;
        }

        if (tcb->snd_una == tcb->snd_nxt)
        {
            continue;
        }

        if (now - tcb->rtx_tick < 2)
        {
            continue;
        }

        if (tcb->rtx_count >= 5)
        {
            tcp_send(
                tcb->rtx_nif,
                tcb,
                TCP_RST | TCP_ACK,
                NULL,
                0);
            if (tcb->syscall_owned)
            {
                net_syscall_tcp_error(i);
            }
            tcb->state = TCP_CLOSED;
            continue;
        }

        uint32_t saved_snd_nxt = tcb->snd_nxt;
        tcb->snd_nxt = tcb->rtx_seq;
        tcp_send(
            tcb->rtx_nif,
            tcb,
            tcb->rtx_flags,
            tcb->rtx_buf,
            tcb->rtx_len);
        tcb->snd_nxt = saved_snd_nxt;

        tcb->rtx_tick = now;
        tcb->rtx_count++;
    }
}

void tcp_input(
    netif_t *nif,
    const ipv4_hdr_t *ip,
    const uint8_t *seg,
    uint16_t len)
{

    if (nif == NULL ||
        ip == NULL ||
        seg == NULL ||
        len < sizeof(tcp_hdr_t))
    {
        return;
    }

    const tcp_hdr_t *hdr = (const tcp_hdr_t *)seg;
    uint16_t header_len = (hdr->data_off >> 4) * 4;

    if (header_len < sizeof(tcp_hdr_t) ||
        header_len > len ||
        tcp_checksum(ip->src_ip, ip->dst_ip, seg, len) != 0)
    {
        return;
    }

    uint8_t flags = hdr->flag;
    uint16_t src_port = ntohs(hdr->src_port);
    uint32_t seq = tcp_ntohl(hdr->seq);
    uint32_t ack = tcp_ntohl(hdr->ack);

    uint16_t dst_port = ntohs(hdr->dst_port);

    tcb_t *tcb = tcp_find(ip->src_ip, src_port, dst_port);

    if (tcb == NULL)
    {
        if (flags == TCP_SYN &&
            port_is_open(&nm_connect, dst_port, 1))
        {
            tcb = tcp_alloc();
            if (tcb != NULL)
            {
                tcb->remote_ip = ip->src_ip;
                tcb->remote_port = src_port;
                tcb->local_port = dst_port;
                tcb->rcv_nxt = seq + 1;
                tcb->iss = 1000;
                tcb->snd_una = tcb->iss;
                tcb->snd_nxt = tcb->iss + 1;
                tcb->state = TCP_SYN_RCVD;
                uint8_t index = tcp_connection_index(tcb);
                if (net_syscall_tcp_new_connection(index, dst_port))
                {
                    tcb->syscall_owned = TRUE;
                }
                if (tcp_send_reliable(
                        nif,
                        tcb,
                        TCP_SYN | TCP_ACK,
                        NULL,
                        0) != 0)
                {
                    memset(tcb, 0, sizeof(*tcb));
                    return;
                }
                puts("TCP SYN_RCVD\n");
                return;
            }
        }

        if (!(flags & TCP_RST))
        {
            tcp_send_rst(
                nif,
                ip->src_ip,
                src_port,
                dst_port,
                seq,
                ack,
                flags,
                len - header_len);
        }
        return;
    }

    switch (tcb->state)
    {
    case TCP_SYN_RCVD:
        if (flags & TCP_RST)
        {
            if (tcb->syscall_owned)
            {
                net_syscall_tcp_error(tcp_connection_index(tcb));
            }
            tcb->state = TCP_CLOSED;
            break;
        }

        if ((flags & TCP_SYN) &&
            seq + 1 == tcb->rcv_nxt)
        {
            tcp_send_reliable(
                nif,
                tcb,
                TCP_SYN | TCP_ACK,
                NULL,
                0);
            break;
        }

        if ((flags & TCP_ACK) &&
            seq == tcb->rcv_nxt &&
            ack == tcb->snd_nxt)
        {
            tcb->snd_una = ack;
            tcb->state = TCP_ESTABLISHED;
            puts("TCP ESTABLISHED\n");
        }
        break;
    case TCP_ESTABLISHED:
        tcp_established(
            nif, tcb, seq, ack, flags,
            seg + header_len, len - header_len);
        break;
    case TCP_LAST_ACK:
        tcp_last_ack(tcb, ack, flags);
        break;

    case TCP_FIN_WAIT_1:
    case TCP_FIN_WAIT_2:
    case TCP_CLOSING:
    case TCP_TIME_WAIT:
        tcp_closing_input(
            nif, tcb, seq, ack, flags,
            seg + header_len, len - header_len);
        break;

    case TCP_SYN_SENT:
        tcp_syn_sent(nif, tcb, seq, ack, flags);
        break;

    default:
        break;
    }
}

int tcp_send(
    netif_t *nif,
    tcb_t *tcb,
    uint8_t flags,
    const void *data,
    uint16_t len)
{
    if (nif == NULL ||
        tcb == NULL ||
        (data == NULL && len != 0))
    {
        return -1;
    }

    if (len + 40 > nif->mtu || len + 40 > 1500)
    {
        return -1;
    }

    uint8_t buf[1500];

    tcp_hdr_t *hdr = (tcp_hdr_t *)buf;

    hdr->src_port = htons(tcb->local_port);
    hdr->dst_port = htons(tcb->remote_port);
    if (flags & TCP_SYN)
    {
        hdr->seq = tcp_htonl(tcb->iss);
    }
    else
    {
        hdr->seq = tcp_htonl(tcb->snd_nxt);
    }

    hdr->data_off = 5 << 4;
    hdr->flag = flags;
    hdr->ugt_ptr = 0;
    hdr->ack = tcp_htonl(tcb->rcv_nxt);
    hdr->window = htons(1024);

    if (len != 0)
    {
        memcpy(buf + 20, data, len);
    }

    hdr->checksum = 0;
    hdr->checksum = tcp_checksum(nif->ip_addr, tcb->remote_ip, buf, len + 20);

    return ipv4_output(nif, tcb->remote_ip, 6, buf, 20 + len);
}