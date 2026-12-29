#ifndef KERNEL_KSH_INTERNAL_H
#define KERNEL_KSH_INTERNAL_H

#include "frm/ksh.h"
#include "manage/_fm.h"

extern stack dir_path;

enum shell_ret
{
    COMM_OK = 0,
    COMM_ERR,

    UNKNOW_ERR,
    GRMMER_ERR,

    ARGS_ERR,
};

enum shell_hash_val
{
    SHELL_CRT_HASH = 0xF5A2F5190CAEA09C,
    SHELL_DEL_HASH = 0xCA9A2418F461F5CA,
    SHELL_INFO_HASH = 0xF5D6A8C57AB94F05,
    SHELL_HELP_HASH = 0x0A9918CC5FA26ABA,
    SHELL_CHG_HASH = 0xF5FAF8190CF91B8B,

    /*네트워크*/
    SHELL_RX_HASH = 0x08DC4C07B57B89F7,
    SHELL_TX_HASH = 0x08C84807B56ADA21,
    SHELL_UDP_HASH = 0x4C8BA3193DFC9564,
    SHELL_UDP_OPEN_HASH = 0xF84F97B4633670E9,
    SHELL_UDP_CLOSE_HASH = 0x9EC2699513C0F9C3,
    SHELL_ARP_HASH = 0xE756B3190570B69E,
    SHELL_IP_HASH = 0x08B74207B55C5CBC,
    SHELL_PING_HASH = 0xBF30E00DC53307A9,
    SHELL_SET_HASH = 0x823B87195CE20E23,
    SHELL_REQ_HASH = 0x89E9AB1960F4A1D3,

    SHELL_L2_HASH = 0x08AD0E07B553AFDB,

    /*특수 명령*/

    SHELL_EDIT_HASH = 0xC2CE0F18F0367E08,
    SHELL_CC_HASH = 0x08A24D07B54A1363,
    SHELL_LOGO_HASH = 0xCE07F1AD70EC5BBA,
};

uint16_t kshputs_error(const char *s);
void fput_uint(uint64_t n);

uint8_t file_split(char **args, fcb_e *current_dir, uint8_t depth);
uint8_t mem_split(char **args);
uint8_t proc_split(char **args);
uint8_t sys_split(char **args);
uint8_t net_split(char **args);

#endif
