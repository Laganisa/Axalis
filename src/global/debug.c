#include "global/_debug.h"
#include "global/_io.h"
#include "manage/_mm.h"

#define toggle TRUE

void dump(const char *name, uint64_t val)
{
    if (toggle)
    {
        puts("[Debug] ");
        puts(name);
        puts(" : ");
        put_hex(val);
        puts("\n");
    }
}

void dump_(const char *name, uint64_t val)
{
    if (toggle)
    {
        puts("\033[34m[Debug] ");
        puts(name);
        puts(" : ");
        put_hex(val);
        puts("\033[0m\n");
    }
}

void _dump(const char *name, uint64_t val)
{
    if (toggle)
    {
        puts("\033[36m[Debug] ");
        puts(name);
        puts(" : ");
        put_hex(val);
        puts("\033[0m\n");
    }
}

void for_dump(const char *name, uint64_t *val, uint8_t num)
{
    if (toggle)
    {
        for (int i = 0; i < num; i++)
        {
            puts("[Debug] ");
            puts(name);
            puts(" : ");
            put_hex(val[i]);
            puts("\n");
        }
    }
}

void for2_dump(const char *name, uint64_t *val, uint8_t num)
{
    if (!toggle || !val)
    {
        return;
    }

    puts("[Debug] ");
    puts(name ? name : "(null)");
    puts(" :\n");

    for (uint8_t i = 0; i < num; i++)
    {
        put_hex2(val[i]);
        puts(" ");
        if ((i + 1) % 5 == 0)
        {
            puts("\n");
        }
    }

    if (num % 5 != 0)
    {
        puts("\n");
    }
}

// 함수 내부에서 함수 호출 인자를 보는 함수
void xxx_dump() {}

void full_stop(void)
{
    disable_irq();

    puts("\ninf loop\n");

    while (1)
    {
        asm volatile("wfe");
    }
}

void enter(const char *name)
{
    if (toggle)
    {
        puts("\n");
        puts("\033[31m[Enter] ");
        puts(name);
        puts("\033[0m\n");
    }
}

void exit(const char *name)
{
    if (toggle)
    {
        puts("\n");
        puts("[Exit] ");
        puts(name);
        puts("\n");
    }
}

void log(const char *name)
{
    if (toggle)
    {
        puts("[Debug] ");
        puts(name);
        puts("\n");
    }
}

void flow(const uint8_t type)
{
    if (type == 0)
    {
        log("flow pass");
    }
    else
    {
        puts("[Debug] ");
        puts("flow test #");
        put_hex2(type);
        puts("\n");
    }
}

#pragma region regs

void reg_x8(void)
{
    if (toggle)
    {
        uint64_t val;

        asm volatile(
            "mov %0, x8"
            : "=r"(val));

        dump("x8", val);
    }
}

void reg_elr_el1(void)
{
    if (toggle)
    {
        uint64_t val;

        asm volatile(
            "mrs %0, elr_el1"
            : "=r"(val));

        dump("elr_el1", val);
    }
}

void reg_esr_el1(void)
{
    if (toggle)
    {
        uint64_t val;

        asm volatile(
            "mrs %0, esr_el1"
            : "=r"(val));

        dump("esr_el1", val);
    }
}

void reg_far_el1(void)
{
    if (toggle)
    {
        uint64_t val;

        asm volatile(
            "mrs %0, far_el1"
            : "=r"(val));

        dump("far_el1", val);
    }
}

void reg_vbar(void)
{
    if (toggle)
    {
        uint64_t vbar;
        asm volatile(
            "mrs %0, vbar_el1"
            : "=r"(vbar));
        dump("vbar_el1", vbar);
    }
}

void reg_cntfrq_el0(void)
{
    uint64_t freq;
    asm volatile(
        "mrs %0, cntfrq_el0"
        : "=r"(freq));
    dump("cntp_frq_el0", freq);
}

#pragma endregion

#pragma region check_used_asm

void check_el0_sync(void)
{
    log("el0_SYNC");
}

void check_el1_sync(void)
{
    log("el1_SYNC");
}

void check_el1_irq(void)
{
    log("el1_IRQ");
}

void check_el0_irq(void)
{
    log("el0_IRQ");
}

void check_loop(void)
{
    log("A loop");
}

void check_inf_loop(void)
{
    log("inf loop");
}

void flow_asm(void)
{
    static int cnt = 0;

    cnt++;

    puts("[Debug] ");
    puts("flow pass in asm ");
    put_hex(cnt);
    puts("\n");
}

#pragma endregion

void proc_dump(const char *name, pcb_t *proc)
{
    if (toggle)
    {
        puts("[Debug] ");
        puts(name);
        puts(" : ");
        put_hex((uint64_t)proc);
        puts("\n");

        puts("[Debug] ");
        puts(name);
        puts(" id : ");
        put_hex(proc->id);
        puts("\n");

        puts("[Debug] ");
        puts(name);
        puts(" sp : ");
        put_hex(proc->regs.sp);
        puts("\n");

        puts("[Debug] ");
        puts(name);
        puts(" elr_el1 : ");
        put_hex(proc->regs.elr_el1);
        puts("\n");

        puts("[Debug] ");
        puts(name);
        puts(" spsr: ");
        put_hex(proc->regs.spsr);
        puts("\n");
    }
}

static void page_dump_hex(uint64_t value)
{
    const char *hex = "0123456789ABCDEF";

    puts("0x");
    for (int shift = 60; shift >= 0; shift -= 4)
    {
        putchar(hex[(value >> shift) & 0xF]);
    }
}

static void page_dump_entries(page_t *page, uint64_t virtual_address, uint8_t level)
{
    if (page == NULL || level > 2)
    {
        return;
    }

    uint8_t shift = 30 - (level * 9);
    for (uint16_t i = 0; i < 512; i++)
    {
        uint64_t entry_virtual_address =
            virtual_address | ((uint64_t)i << shift);
        if (page->is_leaf)
        {
            if (page->frame[i] != 0)
            {
                page_dump_hex(page->frame[i]);
                puts(" : ");
                page_dump_hex(entry_virtual_address);
                puts("\n");
            }
        }
        else if (page->pages[i] != NULL)
        {
            page_dump_entries(page->pages[i], entry_virtual_address, level + 1);
        }
    }
}

/*
    프로세스의 물리 주소와 가상 주소 매핑을 출력
*/
void page_dump(pcb_t *proc)
{
    if (!toggle || proc == NULL || proc->page_i == NULL)
    {
        return;
    }

    page_dump_entries(proc->page_i, 0, 0);
}

void file_dump(const char *name, fcb_t *file)
{
    if (toggle)
    {
        puts("[Debug] ");
        puts(name);
        puts(" : ");
        put_hex((uint64_t)file);
        puts("\n");
        puts("[Debug] ");
        puts(name);
        puts(" id : ");
        put_hex(file->fid);
        puts("\n");
        puts("[Debug] ");
        puts(name);
        puts(" size : ");
        put_hex(file->lens);
        puts("\n");
    }
}

static void debug_dump_bytes(const char *name, const uint8_t *values, uint16_t count)
{
    if (!toggle || values == NULL)
    {
        return;
    }

    puts("[Debug] ");
    puts(name);
    puts(" : ");
    for (uint16_t i = 0; i < count; i++)
    {
        put_hex2(values[i]);
        puts(" ");
    }
    puts("\n");
}

static void debug_dump_u64_array(const char *name, const uint64_t *values, uint16_t count)
{
    if (!toggle || values == NULL)
    {
        return;
    }

    for (uint16_t i = 0; i < count; i++)
    {
        puts("[Debug] ");
        puts(name);
        puts("[");
        put_hex(i);
        puts("] : ");
        put_hex(values[i]);
        puts("\n");
    }
}

void heap_block_dump(heap_block_t *block)
{
    if (!toggle || block == NULL)
    {
        return;
    }

    dump("heap_block.size", block->size);
    dump("heap_block.is_alloc", block->is_alloc);
    dump("heap_block.next", (uint64_t)(uintptr_t)block->next);
    dump("heap_block.prev", (uint64_t)(uintptr_t)block->prev);
}

void proc_regs_dump(proc_regs_t *regs)
{
    if (!toggle || regs == NULL)
    {
        return;
    }

    debug_dump_u64_array("proc_regs.reg_x", regs->reg_x, 31);
    dump("proc_regs.sp", regs->sp);
    dump("proc_regs.spsr", regs->spsr);
    dump("proc_regs.elr_el1", regs->elr_el1);
}

void proc_msg_dump(proc_msg_t *msg)
{
    if (!toggle || msg == NULL)
    {
        return;
    }

    dump("proc_msg.from", msg->from);
    dump("proc_msg.is_call", msg->is_call);
    dump("proc_msg.is_msgbox", msg->is_msgbox);
    dump("proc_msg.len", msg->len);
    debug_dump_bytes("proc_msg.msgbox", msg->msgbox, msg->len < sizeof(msg->msgbox) ? msg->len : sizeof(msg->msgbox));
}

void ctrl_dump(ctrl_t *ctrl)
{
    if (!toggle || ctrl == NULL)
    {
        return;
    }

    dump("ctrl.is_ctrl_alloc", ctrl->is_ctrl_alloc);
    dump("ctrl.is_file", ctrl->is_file);
    dump("ctrl.file_offset", ctrl->file_offset);
    if (ctrl->is_file)
    {
        dump("ctrl.use_file", (uint64_t)(uintptr_t)ctrl->use_file);
    }
    else
    {
        dump("ctrl.use_dev", (uint64_t)(uintptr_t)ctrl->use_dev);
    }
}

void proto_dump(proto_t *proto)
{
    if (!toggle || proto == NULL)
    {
        return;
    }

    dump("proto.rule", proto->rule);
    dump("proto.addr", (uint64_t)(uintptr_t)proto->addr);
}

void dcb_dump(dcb_t *device)
{
    if (!toggle || device == NULL)
    {
        return;
    }

    dump("dcb.name", (uint64_t)(uintptr_t)device->name);
    dump("dcb.base_addr", device->base_addr);
    dump("dcb.irq_nr", device->irq_nr);
}

void fm_exec_hdr_dump(fm_exec_hdr_t *header)
{
    if (!toggle || header == NULL)
    {
        return;
    }

    dump("fm_exec_hdr.magic", header->magic);
    dump("fm_exec_hdr.mode", header->mode);
    dump("fm_exec_hdr.entry", header->entry);
    dump("fm_exec_hdr.image_size", header->image_size);
}

void pack_fcb_dump(pack_fcb_t *file)
{
    if (!toggle || file == NULL)
    {
        return;
    }

    debug_dump_bytes("pack_fcb.alias", (const uint8_t *)file->alias, sizeof(file->alias));
    dump("pack_fcb.checksum", file->checksum);
    dump("pack_fcb.depth", file->depth);
    dump("pack_fcb.auth", file->auth);
    dump("pack_fcb.YYYMMDD", file->YYYMMDD);
    dump("pack_fcb.lens", file->lens);
    dump("pack_fcb.dsk_id", file->dsk_id);
}

void virtio_net_hdr_dump(virtio_net_hdr_t *header)
{
    if (!toggle || header == NULL)
    {
        return;
    }

    dump("virtio_net_hdr.flags", header->flags);
    dump("virtio_net_hdr.gso_type", header->gso_type);
    dump("virtio_net_hdr.hdr_len", header->hdr_len);
    dump("virtio_net_hdr.gso_size", header->gso_size);
    dump("virtio_net_hdr.csum_start", header->csum_start);
    dump("virtio_net_hdr.csum_offset", header->csum_offset);
}

void eth_frame_dump(eth_frame_t *frame)
{
    if (!toggle || frame == NULL)
    {
        return;
    }

    debug_dump_bytes("eth_frame.dst_mac", frame->dst_mac, sizeof(frame->dst_mac));
    debug_dump_bytes("eth_frame.src_mac", frame->src_mac, sizeof(frame->src_mac));
    dump("eth_frame.ethertype", frame->ethertype);
}

void packet_buf_dump(packet_buf_t *packet)
{
    if (!toggle || packet == NULL)
    {
        return;
    }

    virtio_net_hdr_dump(&packet->vhdr);
    eth_frame_dump(&packet->eth);
}

void wcb_dump(wcb_t *window)
{
    if (!toggle || window == NULL)
    {
        return;
    }

    dump("wcb.x", window->x);
    dump("wcb.y", window->y);
    dump("wcb.w", window->w);
    dump("wcb.h", window->h);
    dump("wcb.is_on", window->is_on);
    dump("wcb.pcb_id", window->pcb_id);
}

void gui_cmd_dump(gui_cmd_t *command)
{
    if (!toggle || command == NULL)
    {
        return;
    }

    dump("gui_cmd.type", command->type);
    dump("gui_cmd.pcb_id", command->pcb_id);
    dump("gui_cmd.x", command->x);
    dump("gui_cmd.y", command->y);
    dump("gui_cmd.w", command->w);
    dump("gui_cmd.h", command->h);
    dump("gui_cmd.color", command->color);
    dump("gui_cmd.str", (uint64_t)(uintptr_t)command->str);
    dump("gui_cmd.len", command->len);
}

void elf_ehdr_dump(elf_ehdr_t *header)
{
    if (!toggle || header == NULL)
    {
        return;
    }

    debug_dump_bytes("elf_ehdr.e_ident", header->e_ident, sizeof(header->e_ident));
    dump("elf_ehdr.e_type", header->e_type);
    dump("elf_ehdr.e_machine", header->e_machine);
    dump("elf_ehdr.e_version", header->e_version);
    dump("elf_ehdr.e_entry", header->e_entry);
    dump("elf_ehdr.e_phoff", header->e_phoff);
    dump("elf_ehdr.e_shoff", header->e_shoff);
    dump("elf_ehdr.e_flags", header->e_flags);
    dump("elf_ehdr.e_ehsize", header->e_ehsize);
    dump("elf_ehdr.e_phentsize", header->e_phentsize);
    dump("elf_ehdr.e_phnum", header->e_phnum);
    dump("elf_ehdr.e_shentsize", header->e_shentsize);
    dump("elf_ehdr.e_shnum", header->e_shnum);
    dump("elf_ehdr.e_shstrndx", header->e_shstrndx);
}

void elf_phdr_dump(elf_phdr_t *header)
{
    if (!toggle || header == NULL)
    {
        return;
    }

    dump("elf_phdr.p_type", header->p_type);
    dump("elf_phdr.p_flags", header->p_flags);
    dump("elf_phdr.p_offset", header->p_offset);
    dump("elf_phdr.p_vaddr", header->p_vaddr);
    dump("elf_phdr.p_paddr", header->p_paddr);
    dump("elf_phdr.p_filesz", header->p_filesz);
    dump("elf_phdr.p_memsz", header->p_memsz);
    dump("elf_phdr.p_align", header->p_align);
}

void arp_packet_dump(arp_packet_t *packet)
{
    if (!toggle || packet == NULL)
    {
        return;
    }

    debug_dump_bytes("arp_packet.hardware_type", packet->hardware_type, sizeof(packet->hardware_type));
    debug_dump_bytes("arp_packet.protocol_type", packet->protocol_type, sizeof(packet->protocol_type));
    dump("arp_packet.hardware_size", packet->hardware_size);
    dump("arp_packet.protocol_size", packet->protocol_size);
    debug_dump_bytes("arp_packet.operation", packet->operation, sizeof(packet->operation));
    debug_dump_bytes("arp_packet.sender_mac", packet->sender_mac, sizeof(packet->sender_mac));
    debug_dump_bytes("arp_packet.sender_ip", packet->sender_ip, sizeof(packet->sender_ip));
    debug_dump_bytes("arp_packet.target_mac", packet->target_mac, sizeof(packet->target_mac));
    debug_dump_bytes("arp_packet.target_ip", packet->target_ip, sizeof(packet->target_ip));
}

void ipv4_hdr_dump(ipv4_hdr_t *header)
{
    if (!toggle || header == NULL)
    {
        return;
    }

    dump("ipv4_hdr.ver_ihl", header->ver_ihl);
    dump("ipv4_hdr.tos", header->tos);
    dump("ipv4_hdr.total_len", header->total_len);
    dump("ipv4_hdr.id", header->id);
    dump("ipv4_hdr.flags_frag", header->flags_frag);
    dump("ipv4_hdr.ttl", header->ttl);
    dump("ipv4_hdr.protocol", header->protocol);
    dump("ipv4_hdr.checksum", header->checksum);
    dump("ipv4_hdr.src_ip", header->src_ip);
    dump("ipv4_hdr.dst_ip", header->dst_ip);
}

void netif_dump(netif_t *interface)
{
    if (!toggle || interface == NULL)
    {
        return;
    }

    dump("netif.ip_addr", interface->ip_addr);
    dump("netif.netmask", interface->netmask);
    dump("netif.gateway", interface->gateway);
    dump("netif.mtu", interface->mtu);
    debug_dump_bytes("netif.mac", interface->mac, sizeof(interface->mac));
}

void icmp_hdr_dump(icmp_hdr_t *header)
{
    if (!toggle || header == NULL)
    {
        return;
    }

    dump("icmp_hdr.type", header->type);
    dump("icmp_hdr.code", header->code);
    dump("icmp_hdr.checksum", header->checksum);
    dump("icmp_hdr.id", header->id);
    dump("icmp_hdr.seq", header->seq);
}

void virtio_gpu_ctrl_hdr_dump(virtio_gpu_ctrl_hdr_t *header)
{
    if (!toggle || header == NULL)
    {
        return;
    }

    dump("virtio_gpu_ctrl_hdr.type", header->type);
    dump("virtio_gpu_ctrl_hdr.flags", header->flags);
    dump("virtio_gpu_ctrl_hdr.fence_id", header->fence_id);
    dump("virtio_gpu_ctrl_hdr.ctx_id", header->ctx_id);
    dump("virtio_gpu_ctrl_hdr.padding", header->padding);
}

void virtio_gpu_rect_dump(virtio_gpu_rect_t *rect)
{
    if (!toggle || rect == NULL)
    {
        return;
    }

    dump("virtio_gpu_rect.x", rect->x);
    dump("virtio_gpu_rect.y", rect->y);
    dump("virtio_gpu_rect.width", rect->width);
    dump("virtio_gpu_rect.height", rect->height);
}

void virtio_gpu_resource_create_2d_dump(virtio_gpu_resource_create_2d_t *resource)
{
    if (!toggle || resource == NULL)
    {
        return;
    }

    virtio_gpu_ctrl_hdr_dump(&resource->hdr);
    dump("virtio_gpu_resource_create_2d.resource_id", resource->resource_id);
    dump("virtio_gpu_resource_create_2d.format", resource->format);
    dump("virtio_gpu_resource_create_2d.width", resource->width);
    dump("virtio_gpu_resource_create_2d.height", resource->height);
}

void virtio_gpu_resource_attach_backing_dump(virtio_gpu_resource_attach_backing_t *backing)
{
    if (!toggle || backing == NULL)
    {
        return;
    }

    virtio_gpu_ctrl_hdr_dump(&backing->hdr);
    dump("virtio_gpu_resource_attach_backing.resource_id", backing->resource_id);
    dump("virtio_gpu_resource_attach_backing.num_entries", backing->num_entries);
}

void virtio_gpu_mem_entry_dump(virtio_gpu_mem_entry_t *entry)
{
    if (!toggle || entry == NULL)
    {
        return;
    }

    dump("virtio_gpu_mem_entry.addr", entry->addr);
    dump("virtio_gpu_mem_entry.length", entry->length);
    dump("virtio_gpu_mem_entry.padding", entry->padding);
}

void virtio_gpu_transfer_to_host_2d_dump(virtio_gpu_transfer_to_host_2d_t *transfer)
{
    if (!toggle || transfer == NULL)
    {
        return;
    }

    virtio_gpu_ctrl_hdr_dump(&transfer->hdr);
    virtio_gpu_rect_dump(&transfer->r);
    dump("virtio_gpu_transfer_to_host_2d.offset", transfer->offset);
    dump("virtio_gpu_transfer_to_host_2d.resource_id", transfer->resource_id);
    dump("virtio_gpu_transfer_to_host_2d.padding", transfer->padding);
}

void virtio_gpu_resource_flush_dump(virtio_gpu_resource_flush_t *flush)
{
    if (!toggle || flush == NULL)
    {
        return;
    }

    virtio_gpu_ctrl_hdr_dump(&flush->hdr);
    virtio_gpu_rect_dump(&flush->r);
    dump("virtio_gpu_resource_flush.resource_id", flush->resource_id);
    dump("virtio_gpu_resource_flush.padding", flush->padding);
}

void virtio_gpu_set_scanout_dump(virtio_gpu_set_scanout_t *scanout)
{
    if (!toggle || scanout == NULL)
    {
        return;
    }

    virtio_gpu_ctrl_hdr_dump(&scanout->hdr);
    virtio_gpu_rect_dump(&scanout->r);
    dump("virtio_gpu_set_scanout.scanout_id", scanout->scanout_id);
    dump("virtio_gpu_set_scanout.resource_id", scanout->resource_id);
}

void virtio_gpu_display_one_dump(virtio_gpu_display_one_t *display)
{
    if (!toggle || display == NULL)
    {
        return;
    }

    virtio_gpu_rect_dump(&display->rect);
    dump("virtio_gpu_display_one.enabled", display->enabled);
    dump("virtio_gpu_display_one.flags", display->flags);
}

void virtio_gpu_resp_display_info_dump(virtio_gpu_resp_display_info_t *info)
{
    if (!toggle || info == NULL)
    {
        return;
    }

    virtio_gpu_ctrl_hdr_dump(&info->hdr);
    for (uint8_t i = 0; i < 16; i++)
    {
        puts("[Debug] virtio_gpu_resp_display_info.scanout[");
        put_hex(i);
        puts("]\n");
        virtio_gpu_display_one_dump(&info->scanout[i]);
    }
}

void virtio_input_event_dump(virtio_input_event_t *event)
{
    if (!toggle || event == NULL)
    {
        return;
    }

    dump("virtio_input_event.type", event->type);
    dump("virtio_input_event.code", event->code);
    dump("virtio_input_event.value", event->value);
}