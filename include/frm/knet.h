#ifndef __KERNEL_KNET_H__
#define __KERNEL_KNET_H__

#include "_types.h"
#include "manage/_nm.h"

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

int udp_open(NMv1_connect *cnct, uint16_t port);
int udp_close(NMv1_connect *cnct, uint16_t port);
uint8_t udp_is_open(NMv1_connect *cnct, uint16_t port);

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

void knet(void);

#endif
