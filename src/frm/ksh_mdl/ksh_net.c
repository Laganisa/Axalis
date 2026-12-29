#include "manage/_nm.h"
#include "frm/ksh_internal.h"
#include "frm/ksh.h"
#include "frm/knet.h"

/*
    L3, L4 명령어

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
        kshputs_error("Syntax : net l3 ip ping {ip}\n");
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
    uint8_t ret = COMM_OK;
    uint64_t hash_check = fnv1a_hash_64(args[0]);
    uint64_t targs[7] = {0};

    for (int i = 0; i < 7; i++)
    {
        if (args[i] != NULL)
        {
            targs[i] = str_to_uint(args[i]);
        }
    }

    // 누적 OR 으로 나중에 인자 개수 판별
    uint8_t prefix_targs[7] = {0};

    for (int i = 6; i >= 0; i--)
    {
        prefix_targs[i] = targs[i];
        if (i < 6)
        {
            prefix_targs[i] |= prefix_targs[i + 1];
        }
    }

    switch (hash_check)
    {
    // l3
    case SHELL_L3_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : net l3 {arp|ip|tx|info}\n");
            ret = ARGS_ERR;
            break;
        }

        {
            switch (fnv1a_hash_64(args[1]))
            {
            // arp
            case SHELL_ARP_HASH:
                if (args[2] == NULL)
                {
                    kshputs_error("Syntax : net l3 arp {set {local_ipv4}|req {target_ipv4}}\n");
                    ret = ARGS_ERR;
                    break;
                }

                switch (fnv1a_hash_64(args[2]))
                {
                case SHELL_SET_HASH:
                {
                    uint8_t local_ip[4];
                    if (args[3] == NULL || args[4] != NULL ||
                        !net_parse_ipv4(args[3], local_ip))
                    {
                        kshputs_error("Syntax : net l3 arp set {local_ipv4}\n");
                        ret = ARGS_ERR;
                        break;
                    }

                    if (!knet_arp_set_ipv4(local_ip))
                    {
                        kshputs_error("Failed to set local IPv4 address\n");
                        ret = COMM_ERR;
                        break;
                    }

                    wputs("Local IPv4 set: ");
                    wputs(args[3]);
                    wputs("\n");
                    break;
                }

                case SHELL_REQ_HASH:
                {
                    uint8_t target_ip[4];
                    uint8_t target_mac[6];
                    if (args[3] == NULL || args[4] != NULL ||
                        !net_parse_ipv4(args[3], target_ip))
                    {
                        kshputs_error("Syntax : net l3 arp req {target_ipv4}\n");
                        ret = ARGS_ERR;
                        break;
                    }

                    if (!knet_arp_request(target_ip))
                    {
                        kshputs_error("ARP request could not be sent; set local IPv4 first\n");
                        ret = COMM_ERR;
                        break;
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
                        ret = COMM_ERR;
                        break;
                    }

                    wputs("ARP response received: ");
                    net_print_mac(target_mac);
                    wputs("\n");
                    break;
                }

                default:
                    kshputs_error("Syntax : net l3 arp {set {local_ipv4}|req {target_ipv4}}\n");
                    ret = ARGS_ERR;
                    break;
                }
                break;

            // ip
            case 0x08B74207B55C5CBC:
                if (args[2] == NULL)
                {
                    kshputs_error("Syntax : net l3 ip ping {ip}\n");
                    ret = ARGS_ERR;
                    break;
                }

                switch (fnv1a_hash_64(args[2]))
                {
                // ping
                case 0xBF30E00DC53307A9:
                    if (args[3] == NULL || args[4] != NULL)
                    {
                        kshputs_error("Syntax : net l3 ip ping {ip}\n");
                        ret = ARGS_ERR;
                        break;
                    }

                    ret = net_ping(args[3]);
                    break;

                default:
                    kshputs_error("Syntax : net l3 ip ping {ip}\n");
                    ret = ARGS_ERR;
                    break;
                }

                break;
                // tx
            case SHELL_TX_HASH:

                break;
            // info
            case SHELL_INFO_HASH:

                break;

            default:
                kshputs_error("Syntax : net l3 {arp|ip|tx|info}\n");
                ret = COMM_ERR;
                break;
            }
        }

        break;

    // l4
    case SHELL_L4_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : net l4 {udp|rx|tx|info}\n");
            ret = ARGS_ERR;
            break;
        }

        {
            uint64_t protocol_hash = fnv1a_hash_64(args[1]);
            if (protocol_hash != SHELL_UDP_HASH &&
                prefix_targs[2] != 0)
            {
                kshputs_error("Syntax : net l4 {udp|rx|tx|info}\n");
                ret = ARGS_ERR;
                break;
            }

            switch (protocol_hash)
            {
            case SHELL_UDP_HASH:
                if (args[2] == NULL)
                {
                    kshputs_error("Syntax : net l4 udp {tx|open|close} ...\n");
                    ret = ARGS_ERR;
                    break;
                }

                switch (fnv1a_hash_64(args[2]))
                {
                case SHELL_TX_HASH:
                {
                    uint16_t src_port;
                    uint8_t dst_ip_bytes[4];
                    uint16_t dst_port;
                    if (args[3] == NULL ||
                        args[4] == NULL ||
                        args[5] == NULL ||
                        args[6] == NULL ||
                        !net_parse_port(args[3], &src_port) ||
                        !net_parse_ipv4(args[4], dst_ip_bytes) ||
                        !net_parse_port(args[5], &dst_port))
                    {
                        kshputs_error("Syntax : net l4 udp tx {src_port} {ip} {dst_port} {text}\n");
                        ret = ARGS_ERR;
                        break;
                    }

                    uint32_t dst_ip = net_ipv4_to_u32(dst_ip_bytes);
                    size_t data_len = strlen(args[6]);
                    if (udp_output(
                            &knet_netif,
                            dst_ip,
                            src_port,
                            dst_port,
                            args[6],
                            (uint16_t)data_len) != 0)
                    {
                        kshputs_error("UDP transmit failed\n");
                        ret = COMM_ERR;
                        break;
                    }

                    wputs("UDP sent to ");
                    wputs(args[4]);
                    wputs(":");
                    fput_uint(dst_port);
                    wputs("\n");
                    break;
                }

                case SHELL_UDP_OPEN_HASH:
                case SHELL_UDP_CLOSE_HASH:
                {
                    uint16_t port;
                    if (args[3] == NULL ||
                        args[4] != NULL ||
                        !net_parse_port(args[3], &port))
                    {
                        kshputs_error("Syntax : net l4 udp {open|close} {port}\n");
                        ret = ARGS_ERR;
                        break;
                    }

                    int result;
                    if (fnv1a_hash_64(args[2]) == SHELL_UDP_OPEN_HASH)
                    {
                        result = udp_open(&nm_connect, port);
                    }
                    else
                    {
                        result = udp_close(&nm_connect, port);
                    }

                    if (result != 0)
                    {
                        kshputs_error("UDP port operation failed\n");
                        ret = COMM_ERR;
                        break;
                    }

                    wputs("UDP port ");
                    fput_uint(port);
                    if (fnv1a_hash_64(args[2]) == SHELL_UDP_OPEN_HASH)
                    {
                        wputs(" opened\n");
                    }
                    else
                    {
                        wputs(" closed\n");
                    }
                    break;
                }

                default:
                    kshputs_error("Syntax : net l4 udp {tx|open|close} ...\n");
                    ret = ARGS_ERR;
                    break;
                }
                break;

            // rx
            case SHELL_RX_HASH:

                break;
                // tx
            case SHELL_TX_HASH:

                break;
            // info
            case SHELL_INFO_HASH:

                break;

            default:
                kshputs_error("Syntax : net l4 {udp|rx|tx|info}\n");
                ret = ARGS_ERR;
                break;
            }
        }

        break;

    // 도움
    case SHELL_HELP_HASH:
        if (targs[3] != 0)
        {
            kshputs_error("Syntax : net help\n");
            ret = ARGS_ERR;
            break;
        }

        break;

    default:
        kshputs_error("Syntax : net {command} {args}\n");
        ret = COMM_ERR;
        break;
    }

    return ret;
}