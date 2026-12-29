#include "manage/_nm.h"
#include "frm/ksh_internal.h"
#include "frm/ksh.h"
#include "knet/knet.h"

#pragma region 네트워크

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

uint8_t net_split(char **args)
{
    uint8_t ret = COMM_OK;
    uint64_t hash_check = fnv1a_hash_64(args[0]);
    uint64_t targs[6] = {0};

    for (int i = 0; i < 6; i++)
    {
        if (args[i] != NULL)
        {
            targs[i] = str_to_uint(args[i]);
        }
    }

    // 누적 OR 으로 나중에 인자 개수 판별
    uint8_t prefix_targs[6] = {0};

    for (int i = 5; i >= 0; i--)
    {
        prefix_targs[i] = targs[i] | (i < 5 ? prefix_targs[i + 1] : 0);
    }

    switch (hash_check)
    {
    // l3
    case SHELL_L3_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : net l3 {arp|rx|tx|info}\n");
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
                kshputs_error("Syntax : net l3 {arp|rx|tx|info}\n");
                ret = COMM_ERR;
                break;
            }
        }

        break;

    // l4
    case SHELL_L4_HASH:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : dev dcon {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        {
            switch (fnv1a_hash_64(args[1]))
            {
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

#pragma endregion
