#include "frm/knet.h"
#include "manage/_nm.h"
#include "_macro.h"
#include "global/_io.h"
#include "tools/_asm.h"

static inline uint32_t tcp_htonl(uint32_t value)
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

static tcb_t tcp_conn; // 내 수첩

int tcp_listen(uint16_t port)
{
    if (port == 0 ||
        tcp_conn.state != TCP_CLOSED)
    {
        return -1;
    }

    if (port_open(&nm_connect, port, 1) != 0)
    {
        return -1;
    }

    tcp_conn.local_port = port;
    tcp_conn.state = TCP_LISTEN;
    return 0;
}

static void tcp_established(
    netif_t *nif,
    uint32_t seq,
    uint32_t ack,
    uint8_t flags,
    const uint8_t *data,
    uint16_t data_len)
{

    if (flags & TCP_RST)
    {
        tcp_conn.state = TCP_LISTEN;
        return;
    }
    if (!(flags & TCP_ACK))
    {
        return;
    }
    if (ack > tcp_conn.snd_una && ack <= tcp_conn.snd_nxt)
    {
        tcp_conn.snd_una = ack;
    }
    if (data_len == 0 && !(flags & TCP_FIN))
    {
        return;
    }
    if (seq != tcp_conn.rcv_nxt)
    {
        tcp_send(nif, &tcp_conn, TCP_ACK, NULL, 0);
        return;
    }

    if (data_len > 0)
    {
        // 에코
        tcp_conn.rcv_nxt += data_len;
        tcp_send(nif, &tcp_conn, TCP_ACK | TCP_PSH, data, data_len);
        tcp_conn.snd_nxt += data_len;
    }

    if (flags & TCP_FIN)
    {
        tcp_conn.rcv_nxt += 1;
        tcp_send(nif, &tcp_conn, TCP_ACK | TCP_FIN, NULL, 0);
        tcp_conn.snd_nxt += 1;
        tcp_conn.state = TCP_LAST_ACK;
    }

    return;
}

static void tcp_last_ack(
    uint32_t ack, uint8_t flags)
{
    if (!(flags & TCP_ACK))
    {
        return;
    }

    if (ack != tcp_conn.snd_nxt)
    {
        return;
    }

    tcp_conn.state = TCP_LISTEN;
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
    tcb_t temp = {0};

    temp.remote_ip = remote_ip;
    temp.remote_port = remote_port;
    temp.local_port = local_port;

    if (flags & TCP_ACK)
    {
        temp.snd_nxt = ack;
        tcp_send(nif, &temp, TCP_RST, NULL, 0);
    }
    else
    {
        temp.rcv_nxt = seq + data_len;

        // 6. SYN 있으면 +1, FIN 있으면 +1

        if (flags & TCP_SYN)
        {
            temp.rcv_nxt += 1;
        }
        if (flags & TCP_FIN)
        {
            temp.rcv_nxt += 1;
        }

        tcp_send(nif, &temp, TCP_RST | TCP_ACK, NULL, 0);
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

    if (!port_is_open(&nm_connect, dst_port, 1)) // 반환값 의미 확인
    {
        if (!(flags & TCP_RST))
        {
            tcp_send_rst(nif, ip->src_ip, src_port, dst_port,
                         seq, ack, flags, len - header_len);
        }
        return;
    }

    if (dst_port != tcp_conn.local_port)
    {
        return;
    }

    if (tcp_conn.state != TCP_LISTEN &&
        (ip->src_ip != tcp_conn.remote_ip ||
         src_port != tcp_conn.remote_port))
    {
        tcp_send_rst(
            nif, ip->src_ip, src_port, dst_port,
            seq, ack, flags, len - header_len);
        return;
    }

    switch (tcp_conn.state)
    {
    case TCP_LISTEN:
        if (!(flags & TCP_SYN) ||
            (flags & TCP_ACK) ||
            (flags & TCP_RST))
        {
            break;
        }

        tcp_conn.remote_ip = ip->src_ip;
        tcp_conn.remote_port = src_port;
        tcp_conn.rcv_nxt = seq + 1;
        tcp_conn.iss = 1000;
        tcp_conn.snd_una = tcp_conn.iss;
        tcp_conn.snd_nxt = tcp_conn.iss + 1;
        tcp_conn.state = TCP_SYN_RCVD;
        tcp_send(nif, &tcp_conn, TCP_SYN | TCP_ACK, NULL, 0);
        puts("TCP SYN_RCVD\n");
        break;

    case TCP_SYN_RCVD:
        if (flags & TCP_RST)
        {
            tcp_conn.state = TCP_LISTEN;
            break;
        }

        if ((flags & TCP_SYN) &&
            seq + 1 == tcp_conn.rcv_nxt)
        {
            tcp_send(nif, &tcp_conn, TCP_SYN | TCP_ACK, NULL, 0);
            break;
        }

        if ((flags & TCP_ACK) &&
            seq == tcp_conn.rcv_nxt &&
            ack == tcp_conn.snd_nxt)
        {
            tcp_conn.snd_una = ack;
            tcp_conn.state = TCP_ESTABLISHED;
            puts("TCP ESTABLISHED\n");
        }
        break;
    case TCP_ESTABLISHED:
        tcp_established(
            nif, seq, ack, flags,
            seg + header_len, len - header_len);
        break;
    case TCP_LAST_ACK:
        tcp_last_ack(ack, flags);
        break;
    default:
        break;
    }
}

void tcp_send(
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
        return;
    }

    if (len + 40 > nif->mtu || len + 40 > 1500)
    {
        return;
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

    ipv4_output(nif, tcb->remote_ip, 6, buf, 20 + len);
}