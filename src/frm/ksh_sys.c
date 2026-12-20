#include "ksh_internal.h"
#include "tools/_virtio.h"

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

    switch (hash_check)
    {
    // cpu 종료
    case 0x1A249B1921E2BDEA:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : sys off\n");
            ret = ARGS_ERR;
            break;
        }
        psci_cpu_on();
        break;
    // cpu 켜기
    case 0x08B05807B5566370:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : sys on\n");
            ret = ARGS_ERR;
            break;
        }
        psci_cpu_off();
        break;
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

    case 0x08AD0E07B553AFDB:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : sys l2 {cmd}\n");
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
    case 0xCE07F1AD70EC5BBA:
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

        wputs("\nsys on\n"
              "sys off\n"
              "sys shd\n"
              "sys rbt\n"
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
