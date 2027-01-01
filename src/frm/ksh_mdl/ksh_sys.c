#include "frm/ksh_internal.h"
#include "frm/kedt.h"
#include "global/_meta.h"
#include "global/_shd.h"
#include "manage/_gm.h"
#include "manage/_nm.h"
#include "manage/_wm.h"
#include "tools/_virtio.h"

// tools/utils로 넘기기
static uint8_t parse_sys_uint64(const char *value, uint64_t *result)
{
    uint64_t parsed = 0;

    if (value == NULL || *value == '\0')
    {
        return FALSE;
    }

    while (*value != '\0')
    {
        uint8_t digit;

        if (*value < '0' || *value > '9')
        {
            return FALSE;
        }

        digit = (uint8_t)(*value - '0');
        if (parsed > (~(uint64_t)0 - digit) / 10)
        {
            return FALSE;
        }

        parsed = parsed * 10 + digit;
        value++;
    }

    *result = parsed;
    return TRUE;
}

// tools/utils로 넘기기
static void sys_l2_put_mac(const uint8_t mac[6])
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

// tools/utils로 넘기기
static void sys_l2_put_payload(const uint8_t *payload, uint16_t len)
{
    static const char hex[] = "0123456789ABCDEF";
    char output[512];
    uint16_t out_len = 0;

    for (uint16_t i = 0; i < len; i++)
    {
        if (out_len != 0 && out_len + 3 >= sizeof(output))
        {
            output[out_len] = '\0';
            wputs(output);
            out_len = 0;
        }

        if (i != 0)
        {
            output[out_len++] = ' ';
        }
        output[out_len++] = hex[payload[i] >> 4];
        output[out_len++] = hex[payload[i] & 0x0F];
    }

    if (out_len != 0)
    {
        output[out_len] = '\0';
        wputs(output);
    }
}

static uint8_t sys_l2_print_latest(void)
{
    nm_discap();

    if (!nm_connect.has_rx_packet ||
        nm_connect.last_rx_id >= NETWORK_CACHE_SIZE)
    {
        kshputs_error("No L2 packet received\n");
        puts("No L2 packet received\n");
        return FALSE;
    }

    uint8_t id = nm_connect.last_rx_id;
    uint16_t len = nm_connect.payload_len[id];
    if (len > sizeof(nm_connect.payload_buf[id]))
    {
        kshputs_error("Invalid L2 packet length\n");
        puts("Invalid L2 packet length\n");
        return FALSE;
    }

    wputs("Latest L2 packet\nDestination MAC: ");
    sys_l2_put_mac(nm_connect.payload_dst_mac[id]);
    wputs("\nSource MAC: ");
    sys_l2_put_mac(nm_connect.payload_src_mac[id]);
    wputs("\nEtherType: ");
    whex(nm_connect.payload_type[id]);
    wputs("\nPayload length: ");
    fput_uint(len);
    wputs("\nPayload (hex): ");
    sys_l2_put_payload(nm_connect.payload_buf[id], len);
    wputs("\n");
    return TRUE;
}

static void sys_l2_print_info(void)
{
    uint8_t found_destination = FALSE;

    wputs("L2 destinations:\n");
    for (uint8_t id = 0; id < DST_CACHE_SIZE; id++)
    {
        if (!nm_connect.is_dst[id])
        {
            continue;
        }

        found_destination = TRUE;
        wputs("id ");
        fput_uint(id);
        wputs(" MAC ");
        sys_l2_put_mac(nm_connect.dst_buf[id]);
        wputs("\n");
    }

    if (!found_destination)
    {
        wputs("no destination available\n");
    }

    wputs("Queued RX packets: ");
    fput_uint(nm_connect.nmqueue.count);
    wputs("\n");

    if (nm_connect.has_rx_packet &&
        nm_connect.last_rx_id < NETWORK_CACHE_SIZE)
    {
        wputs("Latest RX packet length: ");
        fput_uint(nm_connect.payload_len[nm_connect.last_rx_id]);
        wputs("\n");
    }
}

uint8_t sys_split(char **args)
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

    fcb_t *now_fcb = NULL;

    if (hash_check == SHELL_HIS_HASH)
    {
        if (args[1] != NULL)
        {
            kshputs_error("Syntax : sys his\n");
            return ARGS_ERR;
        }

        wm_output_capture_replay();
        return COMM_OK;
    }

    switch (hash_check)
    {
    // cpu 종료
    case 0x1A249B1921E2BDEA:
        if (args[1] != NULL)
        {
            kshputs_error("Syntax : sys off\n");
            ret = ARGS_ERR;
            break;
        }
        psci_cpu_off();
        break;
    // cpu 켜기
    case 0x08B05807B5566370:
    {
        uint64_t target_cpu;
        uint64_t entry_point;

        if (args[1] == NULL || args[2] == NULL || args[3] != NULL)
        {
            kshputs_error("Syntax : sys on {target_cpu} {entry_point}\n");
            ret = ARGS_ERR;
            break;
        }

        if (!parse_sys_uint64(args[1], &target_cpu) ||
            !parse_sys_uint64(args[2], &entry_point))
        {
            kshputs_error("CPU ID and entry point must be decimal integers\n");
            ret = ARGS_ERR;
            break;
        }

        psci_cpu_on(target_cpu, entry_point);
        break;
    }
    // 시스템 종료
    case 0x8245A9195CEA9C6E:
        if (args[1] != NULL)
        {
            kshputs_error("Syntax : sys shd\n");
            ret = ARGS_ERR;
            break;
        }
        shutdown();
        break;
    // 시스템 재부팅
    case 0x89ECB41960F6E6F5:
        if (args[1] != NULL)
        {
            kshputs_error("Syntax : sys rbt\n");
            ret = ARGS_ERR;
            break;
        }
        reboot();
        break;

    case SHELL_L2_HASH:
        if (args[1] == NULL)
        {
            kshputs_error("Syntax : sys l2 {rx|tx|info}\n");
            ret = ARGS_ERR;
            break;
        }

        {
            switch (fnv1a_hash_64(args[1]))
            {
            // rx
            case SHELL_RX_HASH:
                if (args[2] != NULL)
                {
                    kshputs_error("Syntax : sys l2 rx\n");
                    ret = ARGS_ERR;
                    break;
                }
                if (!sys_l2_print_latest())
                {
                    ret = COMM_ERR;
                    break;
                }
                break;

            case SHELL_TX_HASH:
            {
                uint64_t id;
                uint64_t type;
                uint8_t payload[255];
                uint16_t len = 0;

                if (args[2] == NULL || args[3] == NULL ||
                    args[4] == NULL || args[5] != NULL)
                {
                    kshputs_error("Syntax : sys l2 tx {id} {type} {text}\n");
                    ret = ARGS_ERR;
                    break;
                }

                if (!parse_sys_uint64(args[2], &id) ||
                    !parse_sys_uint64(args[3], &type) ||
                    id >= DST_CACHE_SIZE || type > 0xFFFF)
                {
                    kshputs_error("L2 id or type is out of range\n");
                    ret = ARGS_ERR;
                    break;
                }

                while (args[4][len] != '\0')
                {
                    if (len >= sizeof(payload))
                    {
                        kshputs_error("L2 text must be 1 to 255 bytes\n");
                        ret = ARGS_ERR;
                        break;
                    }
                    payload[len] = (uint8_t)args[4][len];
                    len++;
                }

                if (ret != COMM_OK)
                {
                    break;
                }

                if (len == 0)
                {
                    kshputs_error("L2 text must be 1 to 255 bytes\n");
                    ret = ARGS_ERR;
                    break;
                }

                if (!nm_send((uint8_t)id, payload, len, (uint16_t)type))
                {
                    kshputs_error("L2 transmission failed\n");
                    ret = COMM_ERR;
                }
                break;
            }

            // info
            case SHELL_INFO_HASH:
                if (args[2] != NULL)
                {
                    kshputs_error("Syntax : sys l2 info\n");
                    ret = ARGS_ERR;
                    break;
                }
                sys_l2_print_info();
                break;

            default:
                kshputs_error("Syntax : sys l2 {rx|tx|info}\n");
                ret = COMM_ERR;
                break;
            }
        }

        break;

    // 에디터 연결
    case 0xC2CE0F18F0367E08:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : sys edt {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        now_fcb = fm_find(fm_record, args[1]);

        if (now_fcb == NULL)
        {
            kshputs_error("unknow file\n");
            ret = UNKNOW_ERR;
            break;
        }

        if (now_fcb->lens == 0)
        {
            kshputs_error("file size err\n");
            ret = UNKNOW_ERR;
            break;
        }

        // 화면을 지우고 호출하기

        // 화면 지우기
        gm_rect(0, 0, 640, 360, 0xFF000000, 0, 0, 640, 360);
        // 호출
        kedt(now_fcb);

        // 정리하기
        gm_rect(0, 0, 640, 360, 0xFF000000, 0, 0, 640, 360);
        break;
    // 컴파일러 연결
    case 0x08A24D07B54A1363:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : sys cc {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        extern uint8_t _task_compiler_start[];

        // 컴파일러 만들기 프로세스로 띄우기
        const char *compiler_argv[] = {"compil.bin", args[1]};

        pcb_t *compil_proc = proc_turn(
            fm_record,
            "compil.bin",
            _task_compiler_start,
            2,
            compiler_argv,
            1);

        if (compil_proc == NULL)
        {
            kshputs_error("compiler process creation failed\n");
            ret = UNKNOW_ERR;

            // 프로세스 지우기
            break;
        }

        // 프로세스 정보 출력
        proc_dump("cc", compil_proc);

        pm_awake(pm_object, 0, compil_proc);

        break;

    // logo 명령
    case SHELL_LOGO_HASH:
        if (args[1] != NULL)
        {
            kshputs_error("Syntax : sys logo\n");
            ret = ARGS_ERR;
            break;
        }

        puts_logo(
            0,
            0);

        break;
    // 도움
    case SHELL_HELP_HASH:
        if (targs[3] != 0)
        {
            kshputs_error("Syntax : sys help\n");
            ret = ARGS_ERR;
            break;
        }

        wputs("\nsys on {target_cpu} {entry_point}\n"
              "sys off\n"
              "sys shd\n"
              "sys rbt\n"
              "sys l2 rx\n"
              "sys l2 tx {id} {type} {text}\n"
              "sys l2 info\n"
              "sys his\n"
              "sys edt {name/path}\n"
              "sys cc {name/path}\n"
              "sys logo\n"
              "sys help\n\n");
        break;
    default:
        kshputs_error("Syntax : sys {command} {args}\n");
        ret = COMM_ERR;
        break;
    }

    return ret;
}
