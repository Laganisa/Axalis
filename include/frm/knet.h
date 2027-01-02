#ifndef __KERNEL_KNET_H__
#define __KERNEL_KNET_H__

#include "_types.h"
#include "manage/_nm.h"

#pragma region route

typedef struct route_t
{
    uint32_t dest;
    uint32_t mask;
    uint32_t gateway;
    uint32_t used;
} route_t;

int route_add(uint32_t dest, uint32_t mask, uint32_t gateway);

int route_del(uint32_t dest, uint32_t mask);
int route_lookup(uint32_t dst_ip, uint32_t *next_hop);
int route_get(uint32_t index, route_t *route);

#pragma endregion

#pragma region arp

// arp 구조체
typedef struct __attribute__((packed))
{
    uint8_t hardware_type[2];
    uint8_t protocol_type[2];
    uint8_t hardware_size;
    uint8_t protocol_size;
    uint8_t operation[2];
    uint8_t sender_mac[6];
    uint8_t sender_ip[4];
    uint8_t target_mac[6];
    uint8_t target_ip[4];

} arp_packet_t;

void knet_arp_input(const uint8_t *data, uint16_t len);
uint8_t knet_arp_set_ipv4(const uint8_t ip[4]);
uint8_t knet_arp_lookup(const uint8_t ip[4], uint8_t mac[6]);
uint8_t knet_arp_request(const uint8_t target_ip[4]);

#pragma endregion

#pragma region ipv4

typedef struct __attribute__((packed))
{
    uint8_t ver_ihl;
    uint8_t tos;
    uint16_t total_len;
    uint16_t id;
    uint16_t flags_frag;
    uint8_t ttl;
    uint8_t protocol;
    uint16_t checksum;
    uint32_t src_ip;
    uint32_t dst_ip;
} ipv4_hdr_t;

typedef struct
{
    uint32_t ip_addr;
    uint32_t netmask;
    uint32_t gateway;
    uint16_t mtu;
    uint8_t mac[6];
} netif_t;

extern netif_t knet_netif;
extern volatile uint8_t icmp_ping_reply_received;

typedef struct __attribute__((packed))
{
    uint8_t type;
    uint8_t code;
    uint16_t checksum;
    uint16_t id;
    uint16_t seq;
} icmp_hdr_t;

uint32_t ipv4_next_hop(
    const netif_t *nif,
    uint32_t dst);

int ipv4_output(
    netif_t *nif,
    uint32_t dst,
    uint8_t proto,
    const void *payload,
    uint16_t len);

void ipv4_input(
    netif_t *nif,
    const uint8_t *pkt,
    size_t len);

uint16_t ipv4_checksum(
    const void *data,
    size_t len);

void icmp_input(
    netif_t *nif,
    uint32_t src,
    const uint8_t *data,
    size_t len);

int icmp_puts_request(
    netif_t *nif,
    uint32_t dst,
    uint16_t id,
    uint16_t seq);

#pragma endregion

#pragma region udp

typedef struct __attribute__((packed))
{
    uint16_t src_port; // 보내는 포트
    uint16_t dst_port; // 받는 포트
    uint16_t len;      // UDP 헤더 8 + 데이터 길이
    uint16_t checksum; // 우선 0 (IPv4에서는 생략 가능)

} udp_hdr_t;

int port_open(NMv1_connect *cnct, uint16_t port, uint8_t mod);
int port_close(NMv1_connect *cnct, uint16_t port, uint8_t mod);
uint8_t port_is_open(NMv1_connect *cnct, uint16_t port, uint8_t mod);

int udp_output(
    netif_t *nif,
    uint32_t dst,
    uint16_t src_port,
    uint16_t dst_port,
    const void *data,
    uint16_t len);
void udp_input(
    netif_t *nif,
    uint32_t src,
    const uint8_t *data,
    size_t len);

#pragma endregion

#pragma region tcp

#define TCP_MAX_CONN 4
#define TCP_RTX_BUF_SIZE 1460
#define TCP_SEND_BUSY -2

enum tcp_flag
{
    TCP_FIN = 0x01,
    TCP_SYN = 0x02,
    TCP_RST = 0x04,
    TCP_PSH = 0x08,
    TCP_ACK = 0x10,
};

typedef enum
{
    TCP_CLOSED,
    TCP_LISTEN,
    TCP_SYN_SENT,
    TCP_SYN_RCVD,
    TCP_ESTABLISHED,
    TCP_FIN_WAIT_1,
    TCP_FIN_WAIT_2,
    TCP_CLOSE_WAIT,
    TCP_CLOSING,
    TCP_LAST_ACK,
    TCP_TIME_WAIT,

} tcp_state_t;

typedef struct __attribute__((packed))
{
    uint16_t src_port; // 보내는 포트
    uint16_t dst_port; // 받는 포트
    uint32_t seq;
    uint32_t ack;
    uint8_t data_off;
    uint8_t flag;

    uint16_t window;
    uint16_t checksum;
    uint16_t ugt_ptr;

} tcp_hdr_t;

typedef struct
{
    tcp_state_t state;
    uint16_t local_port;  // 2
    uint16_t remote_port; // 2
    uint32_t remote_ip;   // 4, ip->src 값 그대로
    uint32_t iss;         // 4, 내 시작 번호
    uint32_t snd_una;     // 4, 아직 확인 못 받은 첫 번호
    uint32_t snd_nxt;     // 4, 다음에 보낼 번호
    uint32_t rcv_nxt;     // 4, 다음에 받을 번호
    netif_t *rtx_nif;
    uint8_t rtx_buf[TCP_RTX_BUF_SIZE];
    uint16_t rtx_len;
    uint32_t rtx_seq;
    uint8_t rtx_flags;
    uint8_t rtx_count;
    uint8_t syscall_owned;
    uint64_t rtx_tick;
} tcb_t;

uint16_t tcp_checksum(uint32_t src_ip, uint32_t dst_ip, const void *seg, uint16_t len);

int tcp_listen(uint16_t port);
int tcp_unlisten(uint16_t port);

int tcp_close(netif_t *nif, tcb_t *tcb);
int tcp_close_index(uint8_t idx);
int tcp_send_index(uint8_t idx, const void *data, uint16_t len);
int tcp_reset_index(uint8_t idx);
int tcp_claim_index(uint8_t idx);
int tcp_release_index(uint8_t idx);
const tcb_t *tcp_get_connection(uint8_t idx);
/* Returns the allocated connection slot, or -1 on failure. */
int tcp_connect(netif_t *nif, uint32_t dst_ip, uint16_t dst_port);
void tcp_input(netif_t *nif, const ipv4_hdr_t *ip, const uint8_t *seg, uint16_t len);
int tcp_send(netif_t *nif, tcb_t *tcb, uint8_t flags, const void *data, uint16_t len);
void tcp_timer(uint64_t now);
uint8_t net_syscall_tcp_new_connection(uint8_t index, uint16_t local_port);
uint8_t net_syscall_tcp_receive(
    uint8_t index,
    const uint8_t *data,
    uint16_t len,
    uint8_t fin,
    uint16_t *accepted_len);
void net_syscall_tcp_error(uint8_t index);

#pragma endregion

void knet(void);

#endif
