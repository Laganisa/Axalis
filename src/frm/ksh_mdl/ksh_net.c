#include "manage/_nm.h"
#include "frm/ksh_internal.h"
#include "frm/ksh.h"
#include "frm/knet.h"

/*
    네트워크 명령어
*/
static uint8_t net_parse_ipv4(const char *text, uint8_t ip[4])
{
    if (text == NULL || ip == NULL)
    {
        return FALSE;
    }

    for (uint8_t octet = 0; octet < 4; octet++)
    {
        uint16_t value = 0;
        uint8_t digits = 0;

        while (*text >= '0' && *text <= '9')
        {
            value = (uint16_t)(value * 10 + (*text - '0'));
            if (value > 255 || ++digits > 3)
            {
                return FALSE;
            }
            text++;
        }

        if (digits == 0)
        {
            return FALSE;
        }
        ip[octet] = (uint8_t)value;

        if (octet < 3)
        {
            if (*text != '.')
            {
                return FALSE;
            }
            text++;
        }
        else if (*text != '\0')
        {
            return FALSE;
        }
    }

    return TRUE;
}

static uint8_t net_parse_ipv4_prefix(
    const char *text,
    uint8_t ip[4],
    uint8_t *bits)
{
    char ip_text[16];
    size_t ip_len = 0;
    uint32_t prefix = 0;

    if (text == NULL || ip == NULL || bits == NULL)
    {
        return FALSE;
    }

    while (text[ip_len] != '\0' && text[ip_len] != '/')
    {
        if (ip_len >= sizeof(ip_text) - 1)
        {
            return FALSE;
        }
        ip_text[ip_len] = text[ip_len];
        ip_len++;
    }

    if (ip_len == 0 || text[ip_len] != '/')
    {
        return FALSE;
    }
    ip_text[ip_len] = '\0';

    text += ip_len + 1;
    if (*text == '\0')
    {
        return FALSE;
    }
    while (*text >= '0' && *text <= '9')
    {
        prefix = prefix * 10 + (uint32_t)(*text - '0');
        if (prefix > 32)
        {
            return FALSE;
        }
        text++;
    }

    if (*text != '\0' || !net_parse_ipv4(ip_text, ip))
    {
        return FALSE;
    }

    *bits = (uint8_t)prefix;
    return TRUE;
}

static uint8_t net_parse_port(const char *text, uint16_t *port)
{
    if (text == NULL || port == NULL || *text == '\0')
    {
        return FALSE;
    }

    uint32_t value = 0;
    while (*text >= '0' && *text <= '9')
    {
        value = value * 10 + (uint32_t)(*text - '0');
        if (value > 65535)
        {
            return FALSE;
        }
        text++;
    }

    if (*text != '\0' || value == 0)
    {
        return FALSE;
    }

    *port = (uint16_t)value;
    return TRUE;
}

static uint8_t net_parse_tcp_index(const char *text, uint8_t *index)
{
    if (text == NULL || index == NULL || *text == '\0')
    {
        return FALSE;
    }

    uint32_t value = 0;
    while (*text >= '0' && *text <= '9')
    {
        value = value * 10 + (uint32_t)(*text - '0');
        if (value >= TCP_MAX_CONN)
        {
            return FALSE;
        }
        ++text;
    }

    if (*text != '\0')
    {
        return FALSE;
    }

    *index = (uint8_t)value;
    return TRUE;
}

static void net_print_mac(const uint8_t mac[6])
{
    static const char hex[] = "0123456789ABCDEF";
    char output[18];

    for (uint8_t i = 0; i < 6; i++)
    {
        output[i * 3] = hex[mac[i] >> 4];
        output[i * 3 + 1] = hex[mac[i] & 0x0F];
        if (i < 5)
        {
            output[i * 3 + 2] = ':';
        }
    }
    output[17] = '\0';
    wputs(output);
}

static uint32_t net_ipv4_to_u32(const uint8_t ip[4])
{
    return (uint32_t)ip[0] |
           ((uint32_t)ip[1] << 8) |
           ((uint32_t)ip[2] << 16) |
           ((uint32_t)ip[3] << 24);
}

static void net_u32_to_ipv4(uint32_t ip, uint8_t bytes[4])
{
    bytes[0] = (uint8_t)ip;
    bytes[1] = (uint8_t)(ip >> 8);
    bytes[2] = (uint8_t)(ip >> 16);
    bytes[3] = (uint8_t)(ip >> 24);
}

static void net_print_ipv4(uint32_t ip)
{
    uint8_t bytes[4];
    net_u32_to_ipv4(ip, bytes);

    for (uint8_t i = 0; i < 4; ++i)
    {
        if (i != 0)
        {
            wputs(".");
        }
        fput_uint(bytes[i]);
    }
}

static uint8_t net_route_prefix_bits(uint32_t mask)
{
    uint8_t bits = 0;
    while (mask != 0)
    {
        mask &= mask - 1;
        bits++;
    }
    return bits;
}

static uint32_t net_ipv4_prefix_mask(uint8_t bits)
{
    if (bits == 0)
    {
        return 0;
    }
    if (bits == 32)
    {
        return 0xFFFFFFFFu;
    }
    return ((uint32_t)1 << bits) - 1;
}

static void net_route_print_list(void)
{
    route_t route;
    uint8_t count = 0;

    wputs("destination/prefix gateway\n");
    for (uint32_t index = 0; index < ROUTE_MAX; index++)
    {
        if (route_get(index, &route) != 0)
        {
            continue;
        }

        net_print_ipv4(route.dest);
        wputs("/");
        fput_uint(net_route_prefix_bits(route.mask));
        wputs(" ");
        if (route.gateway == 0)
        {
            wputs("direct");
        }
        else
        {
            net_print_ipv4(route.gateway);
        }
        wputs("\n");
        count++;
    }

    if (count == 0)
    {
        wputs("(no routes)\n");
    }
}

static const char *net_tcp_state_name(tcp_state_t state)
{
    switch (state)
    {
    case TCP_CLOSED:
        return "CLOSED";
    case TCP_LISTEN:
        return "LISTEN";
    case TCP_SYN_SENT:
        return "SYN_SENT";
    case TCP_SYN_RCVD:
        return "SYN_RCVD";
    case TCP_ESTABLISHED:
        return "ESTABLISHED";
    case TCP_FIN_WAIT_1:
        return "FIN_WAIT_1";
    case TCP_FIN_WAIT_2:
        return "FIN_WAIT_2";
    case TCP_CLOSE_WAIT:
        return "CLOSE_WAIT";
    case TCP_CLOSING:
        return "CLOSING";
    case TCP_LAST_ACK:
        return "LAST_ACK";
    case TCP_TIME_WAIT:
        return "TIME_WAIT";
    default:
        return "UNKNOWN";
    }
}

static uint8_t net_tcp_print_info(void)
{
    wputs("idx state local-port remote-ip:port\n");
    for (uint8_t idx = 0; idx < TCP_MAX_CONN; ++idx)
    {
        const tcb_t *tcb = tcp_get_connection(idx);
        if (tcb == NULL)
        {
            kshputs_error("TCP connection table unavailable\n");
            return FALSE;
        }

        fput_uint(idx);
        wputs(" ");
        wputs(net_tcp_state_name(tcb->state));
        wputs(" ");
        if (tcb->state == TCP_CLOSED)
        {
            wputs("- -\n");
            continue;
        }

        fput_uint(tcb->local_port);
        wputs(" ");
        net_print_ipv4(tcb->remote_ip);
        wputs(":");
        fput_uint(tcb->remote_port);
        wputs("\n");
    }
    return TRUE;
}

static uint64_t net_counter_read(void)
{
    uint64_t counter;
    asm volatile("mrs %0, cntpct_el0" : "=r"(counter));
    return counter;
}

static uint64_t net_counter_frequency(void)
{
    uint64_t frequency;
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    return frequency;
}

static uint8_t net_wait_for_arp(const uint8_t next_hop_ip[4], uint64_t timeout_ticks)
{
    uint64_t start = net_counter_read();
    uint8_t next_hop_mac[6];

    while (!knet_arp_lookup(next_hop_ip, next_hop_mac))
    {
        if (net_counter_read() - start >= timeout_ticks)
        {
            return FALSE;
        }
    }

    return TRUE;
}

static uint8_t net_ping(const char *target_text)
{
    uint8_t target_ip[4];
    if (!net_parse_ipv4(target_text, target_ip))
    {
        kshputs_error("Syntax : net ip ping {ip}\n");
        return ARGS_ERR;
    }

    uint32_t target = net_ipv4_to_u32(target_ip);
    uint32_t next_hop = ipv4_next_hop(&knet_netif, target);
    if (next_hop == 0)
    {
        kshputs_error("No route to host\n");
        return COMM_ERR;
    }

    uint8_t next_hop_ip[4];
    net_u32_to_ipv4(next_hop, next_hop_ip);

    uint64_t frequency = net_counter_frequency();
    if (frequency == 0)
    {
        kshputs_error("System timer is unavailable\n");
        return COMM_ERR;
    }

    static uint16_t sequence;
    sequence++;

    uint8_t next_hop_mac[6];
    uint8_t has_arp = knet_arp_lookup(next_hop_ip, next_hop_mac);
    if (icmp_puts_request(&knet_netif, target, 1, sequence) != 0)
    {
        if (has_arp)
        {
            kshputs_error("Could not send ICMP echo request\n");
            return COMM_ERR;
        }

        if (!net_wait_for_arp(next_hop_ip, frequency / 10))
        {
            kshputs_error("Request timed out while resolving ARP\n");
            return COMM_ERR;
        }

        if (icmp_puts_request(&knet_netif, target, 1, sequence) != 0)
        {
            kshputs_error("Could not send ICMP echo request\n");
            return COMM_ERR;
        }
    }

    uint64_t start = net_counter_read();
    while (!icmp_ping_reply_received)
    {
        if (net_counter_read() - start >= frequency)
        {
            break;
        }
    }

    if (!icmp_ping_reply_received)
    {
        kshputs_error("Request timed out\n");
        return COMM_ERR;
    }

    wputs("Reply from ");
    wputs(target_text);
    wputs(" seq ");
    fput_uint(sequence);
    wputs("\n");
    return COMM_OK;
}

uint8_t net_split(char **args)
{
    if (args == NULL || args[0] == NULL)
    {
        kshputs_error("Syntax : net {arp|ip|udp|tcp|help}\n");
        return ARGS_ERR;
    }

    switch (fnv1a_hash_64(args[0]))
    {
    case SHELL_RUT_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : net rut {add|del|list} ...\n");
            return ARGS_ERR;
        }

        switch (fnv1a_hash_64(args[1]))
        {
        case SHELL_ADD_HASH:
        {
            uint8_t dest_bytes[4];
            uint8_t bits;
            uint32_t gateway;
            if (args[2] == NULL ||
                args[3] == NULL ||
                args[4] != NULL ||
                !net_parse_ipv4_prefix(args[2], dest_bytes, &bits))
            {
                kshputs_error("Syntax : net rut add {ip}/{bits} {gateway}\n");
                return ARGS_ERR;
            }

            if (strcmp((const int8_t *)args[3], (const int8_t *)"0") == 0)
            {
                gateway = 0;
            }
            else
            {
                uint8_t gateway_bytes[4];
                if (!net_parse_ipv4(args[3], gateway_bytes))
                {
                    kshputs_error("Syntax : net rut add {ip}/{bits} {gateway}\n");
                    return ARGS_ERR;
                }
                gateway = net_ipv4_to_u32(gateway_bytes);
            }

            uint32_t mask = net_ipv4_prefix_mask(bits);
            uint32_t dest = net_ipv4_to_u32(dest_bytes) & mask;
            if (route_add(dest, mask, gateway) != 0)
            {
                kshputs_error("Route could not be added\n");
                return COMM_ERR;
            }

            wputs("Route added\n");
            return COMM_OK;
        }

        case SHELL_DEL_HASH:
        {
            uint8_t dest_bytes[4];
            uint8_t bits;
            if (args[2] == NULL ||
                args[3] != NULL ||
                !net_parse_ipv4_prefix(args[2], dest_bytes, &bits))
            {
                kshputs_error("Syntax : net rut del {ip}/{bits}\n");
                return ARGS_ERR;
            }

            uint32_t mask = net_ipv4_prefix_mask(bits);
            uint32_t dest = net_ipv4_to_u32(dest_bytes) & mask;
            if (route_del(dest, mask) != 0)
            {
                kshputs_error("Route not found\n");
                return COMM_ERR;
            }

            wputs("Route deleted\n");
            return COMM_OK;
        }

        case SHELL_LIST_HASH:
            if (args[2] != NULL)
            {
                kshputs_error("Syntax : net rut list\n");
                return ARGS_ERR;
            }
            net_route_print_list();
            return COMM_OK;

        default:
            kshputs_error("Syntax : net rut {add|del|list} ...\n");
            return ARGS_ERR;
        }

    case SHELL_ARP_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : net arp {set {local_ipv4}|req {target_ipv4}}\n");
            return ARGS_ERR;
        }

        switch (fnv1a_hash_64(args[1]))
        {
        case SHELL_SET_HASH:
        {
            uint8_t local_ip[4];
            if (args[2] == NULL ||
                args[3] != NULL ||
                !net_parse_ipv4(args[2], local_ip))
            {
                kshputs_error("Syntax : net arp set {local_ipv4}\n");
                return ARGS_ERR;
            }

            if (!knet_arp_set_ipv4(local_ip))
            {
                kshputs_error("Failed to set local IPv4 address\n");
                return COMM_ERR;
            }

            wputs("Local IPv4 set: ");
            wputs(args[2]);
            wputs("\n");
            return COMM_OK;
        }

        case SHELL_REQ_HASH:
        {
            uint8_t target_ip[4];
            uint8_t target_mac[6];
            if (args[2] == NULL ||
                args[3] != NULL ||
                !net_parse_ipv4(args[2], target_ip))
            {
                kshputs_error("Syntax : net arp req {target_ipv4}\n");
                return ARGS_ERR;
            }

            if (!knet_arp_request(target_ip))
            {
                kshputs_error("ARP request could not be sent\n");
                return COMM_ERR;
            }

            wputs("ARP request sent; waiting for reply...\n");
            uint8_t resolved = FALSE;
            for (volatile uint32_t timeout = 0;
                 timeout < 10000000;
                 timeout++)
            {
                if (knet_arp_lookup(target_ip, target_mac))
                {
                    resolved = TRUE;
                    break;
                }
            }

            if (!resolved)
            {
                kshputs_error("ARP timeout\n");
                return COMM_ERR;
            }

            wputs("ARP response received: ");
            net_print_mac(target_mac);
            wputs("\n");
            return COMM_OK;
        }

        default:
            kshputs_error("Syntax : net arp {set {local_ipv4}|req {target_ipv4}}\n");
            return ARGS_ERR;
        }

    case SHELL_IP_HASH:
        if (args[1] == NULL ||
            fnv1a_hash_64(args[1]) != SHELL_PING_HASH ||
            args[2] == NULL ||
            args[3] != NULL)
        {
            kshputs_error("Syntax : net ip ping {ip}\n");
            return ARGS_ERR;
        }

        return net_ping(args[2]);

    case SHELL_UDP_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : net udp {tx|open|close} ...\n");
            return ARGS_ERR;
        }

        switch (fnv1a_hash_64(args[1]))
        {
        case SHELL_TX_HASH:
        {
            uint16_t src_port;
            uint8_t dst_ip_bytes[4];
            uint16_t dst_port;
            if (args[2] == NULL ||
                args[3] == NULL ||
                args[4] == NULL ||
                args[5] == NULL ||
                args[6] != NULL ||
                !net_parse_port(args[2], &src_port) ||
                !net_parse_ipv4(args[3], dst_ip_bytes) ||
                !net_parse_port(args[4], &dst_port))
            {
                kshputs_error("Syntax : net udp tx {src_port} {ip} {dst_port} {text}\n");
                return ARGS_ERR;
            }

            uint32_t dst_ip = net_ipv4_to_u32(dst_ip_bytes);
            size_t data_len = strlen(args[5]);
            if (udp_output(
                    &knet_netif,
                    dst_ip,
                    src_port,
                    dst_port,
                    args[5],
                    (uint16_t)data_len) != 0)
            {
                kshputs_error("UDP transmit failed\n");
                return COMM_ERR;
            }

            wputs("UDP sent to ");
            wputs(args[3]);
            wputs(":");
            fput_uint(dst_port);
            wputs("\n");
            return COMM_OK;
        }

        case SHELL_UDP_OPEN_HASH:
        case SHELL_UDP_CLOSE_HASH:
        {
            uint16_t port;
            if (args[2] == NULL ||
                args[3] != NULL ||
                !net_parse_port(args[2], &port))
            {
                kshputs_error("Syntax : net udp {open|close} {port}\n");
                return ARGS_ERR;
            }

            int result;
            if (fnv1a_hash_64(args[1]) == SHELL_UDP_OPEN_HASH)
            {
                result = port_open(&nm_connect, port, 0);
            }
            else
            {
                result = port_close(&nm_connect, port, 0);
            }

            if (result != 0)
            {
                kshputs_error("UDP port operation failed\n");
                return COMM_ERR;
            }

            wputs("UDP port ");
            fput_uint(port);
            if (fnv1a_hash_64(args[1]) == SHELL_UDP_OPEN_HASH)
            {
                wputs(" opened\n");
            }
            else
            {
                wputs(" closed\n");
            }
            return COMM_OK;
        }

        default:
            kshputs_error("Syntax : net udp {tx|open|close} ...\n");
            return ARGS_ERR;
        }

    case SHELL_TCP_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : net tcp {cnct|lsn|ulsn|cls|info|tx|rst}\n");
            return ARGS_ERR;
        }
        switch (fnv1a_hash_64(args[1]))
        {
        case SHELL_CNCT_HASH:
        {
            uint8_t dst_ip_bytes[4];
            uint16_t dst_port;
            if (args[2] == NULL ||
                args[3] == NULL ||
                args[4] != NULL ||
                !net_parse_ipv4(args[2], dst_ip_bytes) ||
                !net_parse_port(args[3], &dst_port))
            {
                kshputs_error("Syntax : net tcp cnct {ip} {port}\n");
                return ARGS_ERR;
            }

            uint32_t dst_ip = net_ipv4_to_u32(dst_ip_bytes);
            uint32_t next_hop = ipv4_next_hop(&knet_netif, dst_ip);
            if (next_hop == 0)
            {
                kshputs_error("No route to host\n");
                return COMM_ERR;
            }

            uint8_t next_hop_ip[4];
            uint8_t next_hop_mac[6];
            net_u32_to_ipv4(next_hop, next_hop_ip);
            if (!knet_arp_lookup(next_hop_ip, next_hop_mac))
            {
                uint64_t frequency = net_counter_frequency();
                if (frequency == 0)
                {
                    kshputs_error("System timer is unavailable\n");
                    return COMM_ERR;
                }
                if (!knet_arp_request(next_hop_ip) ||
                    !net_wait_for_arp(next_hop_ip, frequency / 10))
                {
                    kshputs_error("Request timed out while resolving ARP\n");
                    return COMM_ERR;
                }
            }

            int idx = tcp_connect(&knet_netif, dst_ip, dst_port);
            if (idx < 0)
            {
                kshputs_error("TCP connection could not be started\n");
                return COMM_ERR;
            }

            wputs("TCP connection ");
            fput_uint((uint64_t)idx);
            wputs(" connecting to ");
            wputs(args[2]);
            wputs(":");
            fput_uint(dst_port);
            wputs("\n");
            return COMM_OK;
        }

        case SHELL_LSN_HASH:
            if (args[1] == NULL ||
                args[2] == NULL ||
                args[3] != NULL)
            {
                kshputs_error("Syntax : net tcp listen {port}\n");
                return ARGS_ERR;
            }

            {
                uint16_t port;
                if (!net_parse_port(args[2], &port))
                {
                    kshputs_error("Syntax : net tcp lsn {port}\n");
                    return ARGS_ERR;
                }

                if (tcp_listen(port) == 0)
                {
                    wputs("TCP listening on port ");
                    fput_uint(port);
                    wputs("\n");
                    return COMM_OK;
                }

                kshputs_error("TCP listen failed\n");
                return COMM_ERR;
            }
        case SHELL_ULSN_HASH:
            if (args[1] == NULL ||
                args[2] == NULL ||
                args[3] != NULL)
            {
                kshputs_error("Syntax : net tcp ulsn {port}\n");
                return ARGS_ERR;
            }

            {
                uint16_t port;
                if (!net_parse_port(args[2], &port))
                {
                    kshputs_error("Syntax : net tcp ulsn {port}\n");
                    return ARGS_ERR;
                }

                if (tcp_unlisten(port) == 0)
                {
                    wputs("TCP unlisten on port ");
                    fput_uint(port);
                    wputs("\n");
                    return COMM_OK;
                }

                kshputs_error("TCP unlisten failed\n");
                return COMM_ERR;
            }

        case SHELL_CLS_HASH:
        {
            uint8_t idx;
            if (args[2] == NULL || args[3] != NULL)
            {
                kshputs_error("Syntax : net tcp cls {idx}\n");
                return ARGS_ERR;
            }
            if (!net_parse_tcp_index(args[2], &idx))
            {
                kshputs_error("TCP connection index is out of range\n");
                return ARGS_ERR;
            }
            if (tcp_close_index(idx) != 0)
            {
                kshputs_error("TCP close failed\n");
                return COMM_ERR;
            }

            wputs("TCP connection ");
            fput_uint(idx);
            wputs(" closing\n");
            return COMM_OK;
        }

        case SHELL_INFO_HASH:
            if (args[2] != NULL)
            {
                kshputs_error("Syntax : net tcp info\n");
                return ARGS_ERR;
            }
            return net_tcp_print_info() ? COMM_OK : COMM_ERR;

        case SHELL_TX_HASH:
        {
            uint8_t idx;
            if (args[2] == NULL ||
                args[3] == NULL ||
                args[4] != NULL ||
                !net_parse_tcp_index(args[2], &idx))
            {
                kshputs_error("Syntax : net tcp tx {idx} {text}\n");
                return ARGS_ERR;
            }

            size_t len = strlen(args[3]);
            if (len == 0 || len > TCP_RTX_BUF_SIZE)
            {
                kshputs_error("TCP text length is out of range\n");
                return ARGS_ERR;
            }
            if (tcp_send_index(idx, args[3], (uint16_t)len) != 0)
            {
                kshputs_error("TCP send failed; check connection state and pending ACK\n");
                return COMM_ERR;
            }

            wputs("TCP data sent on connection ");
            fput_uint(idx);
            wputs("\n");
            return COMM_OK;
        }

        case SHELL_RST_HASH:
        {
            uint8_t idx;
            if (args[2] == NULL ||
                args[3] != NULL ||
                !net_parse_tcp_index(args[2], &idx))
            {
                kshputs_error("Syntax : net tcp rst {idx}\n");
                return ARGS_ERR;
            }
            if (tcp_reset_index(idx) != 0)
            {
                kshputs_error("TCP reset failed\n");
                return COMM_ERR;
            }

            wputs("TCP connection ");
            fput_uint(idx);
            wputs(" reset\n");
            return COMM_OK;
        }

        default:
            kshputs_error("Syntax : net tcp {cnct|lsn|ulsn|cls|info|tx|rst}\n");
            return ARGS_ERR;
        }

    case SHELL_HELP_HASH:
        if (args[1] != NULL)
        {
            kshputs_error("Syntax : net help\n");
            return ARGS_ERR;
        }
        wputs("net arp {set|req} ...\n"
              "net rut {add|del|list} ...\n"
              "net ip ping {ip}\n"
              "net udp {tx|open|close} ...\n"
              "net tcp cnct {ip} {port}\n"
              "net tcp lsn {port}\n"
              "net tcp ulsn {port}\n"
              "net tcp cls {idx}\n"
              "net tcp info\n"
              "net tcp tx {idx} {text}\n"
              "net tcp rst {idx}\n");
        return COMM_OK;

    default:
        kshputs_error("Syntax : net {arp|ip|udp|tcp|help}\n");
        return COMM_ERR;
    }
}