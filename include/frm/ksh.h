#ifndef __KERNEL_KSH_H__
#define __KERNEL_KSH_H__

#include "global/_io.h"
#include "tools/_asm.h"
#include "global/_debug.h"
#include "tools/_font.h"
#include "tools/_dstruc.h"
#include "tools/_hash.h"

void kshell(void);
void ksh_record_proc_exit(uint8_t pid, int32_t status);
void ksh_flush_proc_exits(void);

#endif