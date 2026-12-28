#ifndef __KERNEL_KNET_H__
#define __KERNEL_KNET_H__

#include "_types.h"

typedef struct __attribute__((packed))
{
    uint8_t ver_ihl;     // 상위 4비트: Version(4), 하위 4비트: IHL(5~15)
    uint8_t tos;         // Type of Service (초기엔 0)
    uint16_t total_len;  // 헤더 + 페이로드 전체 길이 (Network Byte Order)
    uint16_t id;         // Identification (송신 시 단조 증가 카운터)
    uint16_t flags_frag; // Flags(3비트) + Fragment Offset(13비트) -> 초기엔 DF(0x4000) 또는 0
    uint8_t ttl;         // Time to Live (보통 64)
    uint8_t protocol;    // 1: ICMP, 6: TCP, 17: UDP
    uint16_t checksum;   // Header Checksum
    uint32_t src_ip;     // 출발지 IPv4 주소
    uint32_t dst_ip;     // 목적지 IPv4 주소
} ipv4_hdr_t;

// 단일 NIC 인터페이스 설정
typedef struct
{
    uint32_t ip_addr; // 내 IP (예: 10.0.2.15)
    uint32_t netmask; // 서브넷 마스크 (예: 255.255.255.0)
    uint32_t gateway; // 기본 게이트웨이 (예: 10.0.2.2)
    uint16_t mtu;     // 최대 전송 단위 (이더넷 기본 1500)
    uint8_t mac[6];   // 내 MAC 주소
} netif_t;

void knet(void);

#endif