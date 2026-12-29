#include "frm/ksh.h"
#include "frm/ksh_internal.h"
#include "frm/kedt.h"
#include "global/_io.h"
#include "global/_meta.h"
#include "global/_shd.h"
#include "manage/_nm.h"
#include "manage/_wm.h"
#include "manage/_gm.h"

enum shell_incode
{
    PIPE_INCO = 1641,
    BACK_INCO = 1477,
    REDI_INCO = 1621,
    SCRI_INCO = 1649,
};

stack dir_path;
static uint8_t path_buf[3];

static uint64_t shell_buf[10];
static uint8_t shell_buf_head;
static uint8_t shell_buf_count;
static uint8_t shell_buf_overflow;

void ksh_record_proc_exit(uint8_t pid, int32_t status)
{
    if (shell_buf_count == sizeof(shell_buf) / sizeof(shell_buf[0]))
    {
        shell_buf_overflow = TRUE;
        return;
    }

    uint8_t tail =
        (uint8_t)((shell_buf_head + shell_buf_count) %
                  (sizeof(shell_buf) / sizeof(shell_buf[0])));
    shell_buf[tail] = ((uint64_t)pid << 32) | (uint32_t)status;
    shell_buf_count++;
}

void ksh_flush_proc_exits(void)
{
    if (shell_buf_overflow)
    {
        kshputs_error("Process exit buffer full; some results were lost\n");
        shell_buf_overflow = FALSE;
    }

    while (shell_buf_count != 0)
    {
        uint64_t result = shell_buf[shell_buf_head];
        uint8_t pid = (uint8_t)(result >> 32);
        int32_t status = (int32_t)(uint32_t)result;

        wputs("Process ");
        fput_uint(pid);
        wputs(" exited with code ");
        if (status < 0)
        {
            wputs("-");
            fput_uint((uint32_t)(-(int64_t)status));
        }
        else
        {
            fput_uint((uint32_t)status);
        }
        wputs("\n");

        shell_buf_head =
            (uint8_t)((shell_buf_head + 1) %
                      (sizeof(shell_buf) / sizeof(shell_buf[0])));
        shell_buf_count--;
    }
}

#pragma region shell 내부 함수

static fcb_e *kcurrent_dir(void)
{
    if (dir_path.empty(&dir_path))
    {
        return NULL;
    }

    uint8_t dir_id = dir_path.buffer[dir_path.head - 1];
    if (dir_id >= fm_record->all_dir_num)
    {
        return NULL;
    }

    return &(fm_record->FMv3_dir_mem[dir_id]);
}

uint16_t kshputs_error(const char *s)
{
    return wputs_color(s, 0xFFFF0000);
}

void fput_uint(uint64_t n)
{
    int8_t buf[21];
    int32_t i = 19;
    buf[20] = '\0';

    if (n == 0)
        buf[i--] = '0';

    while (n > 0 && i >= 0)
    {
        buf[i--] = (n % 10) + '0';
        n /= 10;
    }
    wputs((const char *)&buf[i + 1]);
}

// 현재 작업 경로를 나타내는 로직
// 스택에 저장된 경로 요소를 루트부터 출력
static void kpath()
{
    wputs("ax:");
    wputs("/");

    for (uint32_t i = 0; i < dir_path.count; i++)
    {
        uint8_t dir_id = dir_path.buffer[i];
        if (dir_id >= fm_record->all_dir_num)
        {
            kshputs_error("(invalid path)");
            return;
        }

        if (i != 0)
        {
            wputs("/");
        }
        wputs((const char *)fm_record->FMv3_dir_mem[dir_id].alias);
    }
    wputs("> ");
}

#pragma endregion

#pragma region 장치

/*
    장치

    con
    dcon
    info
    open
    close
*/
static uint8_t dev_split(char **args)
{
    uint8_t ret;
    uint64_t hash_check = fnv1a_hash_64(args[0]);
    uint64_t targs[6] = {0};

    for (int i = 0; i < 6; i++)
    {
        targs[i] = str_to_uint(args[i]);
    }

    // 누적 OR 으로 나중에 인자 개수 판별
    uint8_t prefix_targs[6] = {0};

    for (int i = 5; i >= 0; i--)
    {
        prefix_targs[i] = targs[i] | (i < 5 ? prefix_targs[i + 1] : 0);
    }

    switch (hash_check)
    {
    // 장치 연결
    case 0xF604F1190D01642B:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : dev con {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        break;

    // 장치 분리
    case 0x73A50667267E3819:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : dev dcon {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        break;

    // 장치 정보
    case 0xF5D6A8C57AB94F05:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : dev info {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        break;

    // 장치 열기
    case 0xF84F97B4633670E9:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : dev opn {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        break;

    // 장치 닫기
    case 0x9EC2699513C0F9C3:
        if (prefix_targs[2] != 0)
        {
            kshputs_error("Syntax : dev cls {name/path}\n");
            ret = ARGS_ERR;
            break;
        }

        break;

    // 도움
    case 0x0A9918CC5FA26ABA:
        if (targs[3] != 0)
        {
            kshputs_error("Syntax : dev help\n");
            ret = ARGS_ERR;
            break;
        }

        break;

    default:
        kshputs_error("Syntax : dev {command} {args}\n");
        ret = COMM_ERR;
        break;
    }

    return ret;
}

#pragma endregion

// 문자열이 같은지 확인
#define CMD_IS(s, lit) (strcmp((const int8_t *)(s), (const int8_t *)(lit)) == 0)

// 다음 토큰 하나를 잘라서 반환 (없으면 0)
static char *next_token(char *args, int *i)
{
    // 공백이나 쉼표 등 구분자 건너뛰기
    while (args[*i] == ' ' || args[*i] == ',')
    {
        args[*i] = '\0'; // 원본 문자열을 널 문자로 끊어줌 (선택 사항이지만 안전함)
        (*i)++;
    }

    if (args[*i] == '\0')
    {
        return 0;
    }

    char *start = &args[*i];

    // 다음 공백이나 널 문자가 나올 때까지 이동
    while (args[*i] != '\0' && args[*i] != ' ' && args[*i] != ',')
    {
        (*i)++;
    }

    // 토큰 끝 끊기
    if (args[*i] != '\0')
    {
        args[*i] = '\0';
        (*i)++;
    }

    return start;
}

// 프롬포트를 분리하는 로직
static void ksplit(char *args)
{
    // 인코딩 값
    uint32_t incode = (uint32_t)args[0];

    // 제어 변수
    uint8_t con = 0b1111;

    // 입력 길이 확인 (최대 64글자)
    int len = 0;
    while (len <= 64 && args[len] != '\0')
    {
        len++;
    }

    // 처리로직
    int i = 0;
    int grammar_err = 0;
    char *target = next_token(args, &i);

    // 빈 입력
    if (target == 0)
    {
        return;
    }

    // 만약 제어 명령이라면?
    // 파이프라인
    if (CMD_IS(target, "pipe"))
    {
        con = 0b0000;
        target = next_token(args, &i);
    }
    // 백그라운드
    else if (CMD_IS(target, "back"))
    {
        con = 0b0000;
        target = next_token(args, &i);
    }
    // 리디렉션
    else if (CMD_IS(target, "redi"))
    {
        con = 0b0000;
        target = next_token(args, &i);
    }
    // 스크립트
    else if (CMD_IS(target, "scri"))
    {
        con = 0b0000;
        target = next_token(args, &i);
    }
    // 아무 제어 명령이 없다면?
    else
    {
        // 아무것도 안하기
    }

    // 제어 명령 뒤에 대상이 없거나, 제어 명령이 두 번 오면 문법 오류
    if (target == 0 ||
        CMD_IS(target, "pipe") || CMD_IS(target, "back") ||
        CMD_IS(target, "redi") || CMD_IS(target, "scri"))
    {
        grammar_err = 1;
    }

    // char * 형 배열 준비 (최대 7개)
    char *command[7] = {0};
    int temp_idx = 0;

    // 위쪽 파싱에서 멈춘 위치 i부터 시작
    while (temp_idx < 7)
    {
        char *tok = next_token(args, &i);

        if (tok == 0)
        {
            break;
        }

        // 토큰의 시작 주소를 포인터 배열에 저장
        command[temp_idx++] = tok;
    }

    // 7개를 넘는 인자가 남았는지 확인
    int too_many = next_token(args, &i) != 0;

    uint8_t allow_seven_args = FALSE;
    if (!grammar_err &&
        target != NULL &&
        temp_idx == 7 &&
        CMD_IS(target, "net") &&
        CMD_IS(command[0], "l4") &&
        CMD_IS(command[1], "udp") &&
        CMD_IS(command[2], "tx"))
    {
        allow_seven_args = TRUE;
    }

    // 리턴 변수 받는 부분
    uint8_t ret = UNKNOW_ERR;

    // 문법
    if (grammar_err)
    {
        ret = GRMMER_ERR;
    }
    // 길이, 인자 개수
    else if (len > 64 ||
             too_many ||
             (temp_idx > 6 && !allow_seven_args))
    {
        ret = ARGS_ERR;
    }
    // 메모리
    else if (CMD_IS(target, "mem") && (con & 0b1))
    {
        // kshputs_error("sorry yet devo\n");
        ret = mem_split(command);
    }
    // 프로세스
    else if (CMD_IS(target, "proc") &&
             ((con >> 1 & 0b1)))
    {
        // kshputs_error("sorry yet devo\n");
        ret = proc_split(command);
    }
    // 파일
    else if (CMD_IS(target, "file") &&
             ((con >> 2) & 0b1))
    {
        fcb_e *current_dir = kcurrent_dir();
        uint8_t depth = dir_path.count == 0 ? 0 : (uint8_t)(dir_path.count - 1);
        ret = file_split(command, current_dir, depth);
    }
    // 장치
    else if (CMD_IS(target, "dev") &&
             ((con >> 3) & 0b1))
    {
        kshputs_error("sorry yet devo\n");
        // ret = dev_split(command);
        ret = COMM_OK;
    }
    // 디렉터리
    else if (CMD_IS(target, "dir"))
    {
        kshputs_error("sorry yet devo\n");
        // ret = dir_split(command);
        ret = COMM_OK;
    }
    // 시스템
    else if (CMD_IS(target, "sys"))
    {
        // kshputs_error("sorry yet devo\n");
        ret = sys_split(command);
    }
    else if (CMD_IS(target, "net"))
    {
        // kshputs_error("sorry yet devo\n");
        ret = net_split(command);
    }
    // 도움
    else if (CMD_IS(target, "help"))
    {
        wputs("\naxKernel shell help:\n");
        wputs("mem  {cmd} \n");
        wputs("proc {cmd} \n");
        wputs("file {cmd} \n");
        wputs("dir  {cmd} \n");
        wputs("net  {cmd} \n");
        wputs("dev  {cmd} \n");
        wputs("sys  {cmd} \n\n");

        ret = COMM_OK;
    }
    else
    {
        put_hex(incode);
    }

    // ret에 맞는 처리
    switch (ret)
    {
    // 잘못된 범주 선택
    case COMM_OK:
        break;

    case UNKNOW_ERR:
        kshputs_error("Invalid category selected\n");
        break;

    // 문법 오류
    case GRMMER_ERR:
        kshputs_error("Grammar error\n");
        break;

    // 인자 전달 오류
    case ARGS_ERR:
        kshputs_error("Invalid arguments\n");
        break;

    // 명령 오류
    case COMM_ERR:
        kshputs_error("Command error\n");
        break;
    // 그 외 예상치 못한 오류
    default:
        kshputs_error("Unexpected error\n");
        break;
    }
}
// 기초적인 커널 내장 쉘
void kshell(void)
{
    enable_irq();

    // 경로 설정
    stack_init(&dir_path, path_buf, sizeof(path_buf));
    fcb_e *root_dir = fm_dir_find(fm_record, "root");

    if (root_dir == NULL)
    {
        kshputs_error("Shell root directory unavailable\n");
        return;
    }

    dir_path.push(&dir_path, (uint8_t)root_dir->fid);

    enter("kernel in shell");
    wm_console_line = 80 / 8;
    wm_console_xpixel = 0;

    char prompt[64];

    while (1)
    {
        // 경로 출력하고
        kpath();

        // 입력 받고
        if (wget(prompt, sizeof(prompt)) < 0)
        {
            return;
        }

        // 입력을 정규화 및 적용
        ksplit(prompt);
    }
}