#ifndef __KERNEL_DEBUG_H__
#define __KERNEL_DEBUG_H__

#include "_types.h"
#include "frm/knet.h"
#include "global/_alloc.h"
#include "global/_meta.h"
#include "manage/_pm.h"
#include "manage/_fm.h"
#include "manage/_mm.h"
#include "manage/_nm.h"
#include "manage/_wm.h"
#include "tools/_virtio.h"

void dump(const char *name, uint64_t val);
void full_stop(void);
void enter(const char *name);
void log(const char *name);
void flow(const uint8_t type);
void exit(const char *name);
void for_dump(const char *name, uint64_t *val, uint8_t num);

void dump_(const char *name, uint64_t val);
void _dump(const char *name, uint64_t val);

void reg_x8(void);
void reg_elr_el1(void);
void reg_esr_el1(void);
void reg_far_el1(void);
void reg_vbar(void);
void reg_cntfrq_el0(void);

void check_el1_sync(void);
void check_el0_sync(void);
void check_el1_irq(void);
void check_el0_irq(void);
void check_inf_loop(void);
void flow_asm(void);
void check_loop(void);

void proc_dump(const char *name, pcb_t *proc);
void page_dump(pcb_t *proc);
void file_dump(const char *name, fcb_t *file);
void heap_block_dump(heap_block_t *block);
void proc_regs_dump(proc_regs_t *regs);
void proc_msg_dump(proc_msg_t *msg);
void ctrl_dump(ctrl_t *ctrl);
void proto_dump(proto_t *proto);
void dcb_dump(dcb_t *device);
void fm_exec_hdr_dump(fm_exec_hdr_t *header);
void pack_fcb_dump(pack_fcb_t *file);
void virtio_net_hdr_dump(virtio_net_hdr_t *header);
void eth_frame_dump(eth_frame_t *frame);
void packet_buf_dump(packet_buf_t *packet);
void wcb_dump(wcb_t *window);
void gui_cmd_dump(gui_cmd_t *command);
void elf_ehdr_dump(elf_ehdr_t *header);
void elf_phdr_dump(elf_phdr_t *header);
void arp_packet_dump(arp_packet_t *packet);
void ipv4_hdr_dump(ipv4_hdr_t *header);
void netif_dump(netif_t *interface);
void icmp_hdr_dump(icmp_hdr_t *header);
void virtio_gpu_ctrl_hdr_dump(virtio_gpu_ctrl_hdr_t *header);
void virtio_gpu_rect_dump(virtio_gpu_rect_t *rect);
void virtio_gpu_resource_create_2d_dump(virtio_gpu_resource_create_2d_t *resource);
void virtio_gpu_resource_attach_backing_dump(virtio_gpu_resource_attach_backing_t *backing);
void virtio_gpu_mem_entry_dump(virtio_gpu_mem_entry_t *entry);
void virtio_gpu_transfer_to_host_2d_dump(virtio_gpu_transfer_to_host_2d_t *transfer);
void virtio_gpu_resource_flush_dump(virtio_gpu_resource_flush_t *flush);
void virtio_gpu_set_scanout_dump(virtio_gpu_set_scanout_t *scanout);
void virtio_gpu_display_one_dump(virtio_gpu_display_one_t *display);
void virtio_gpu_resp_display_info_dump(virtio_gpu_resp_display_info_t *info);
void virtio_input_event_dump(virtio_input_event_t *event);

#endif