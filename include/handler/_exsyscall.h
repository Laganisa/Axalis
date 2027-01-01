#ifndef __KERNEL_EXSYSCALL_H__
#define __KERNEL_EXSYSCALL_H__

#include "_types.h"

uint64_t sys_net_open(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);
uint64_t sys_net_close(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);
uint64_t sys_net_send(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);
uint64_t sys_net_rece(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);
uint64_t sys_net_state(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);
uint64_t sys_net_accept(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);
uint64_t sys_net_listen(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);
uint64_t sys_net_connect(
    uint64_t arg1,
    uint64_t arg2,
    uint64_t arg3,
    uint64_t arg4,
    uint64_t arg5);

void net_syscall_close_process(uint8_t pid);
void net_syscall_udp_receive(
    uint32_t src_ip,
    uint16_t src_port,
    uint16_t dst_port,
    const uint8_t *data,
    uint16_t len);

#endif
