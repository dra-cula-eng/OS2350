#ifndef _LWIPOPTS_H
#define _LWIPOPTS_H

// Common settings used in most pico_w examples (see pico-examples pico_w/wifi/lwipopts_examples_common.h)
#define NO_SYS                      1
#define LWIP_SOCKET                 0
#define LWIP_COMPAT_SOCKETS         0
#define LWIP_NETCONN                0
#define LWIP_NETIF_TX_SINGLE_PBUF   1

#define LWIP_IPV4                   1
#define LWIP_TCP                    1
#define LWIP_UDP                    1
#define LWIP_ICMP                   1
#define LWIP_RAW                    1
#define LWIP_DHCP                   1
#define LWIP_DNS                    1
#define LWIP_ARP                    1
#define LWIP_ETHERNET               1

#define DHCP_DOES_ARP_CHECK         0
#define LWIP_DHCP_DOES_ACD_CHECK    0

#define TCP_MSS                     1460
#define TCP_WND                     (8 * TCP_MSS)
#define TCP_SND_BUF                 (8 * TCP_MSS)
#define TCP_SND_QUEUELEN            ((4 * (TCP_SND_BUF) + (TCP_MSS - 1)) / (TCP_MSS))

#define LWIP_ND6_NUM_ROUTERS        0
#define LWIP_ND6_NUM_PREFIXES       0

#define LWIP_IGMP                   0
#define LWIP_MDNS_RESPONDER         0

#define LWIP_NUM_NETIF_CLIENT_DATA  0

#define LWIP_NETIF_STATUS_CALLBACK  1
#define LWIP_NETIF_LINK_CALLBACK    1
#define LWIP_NETIF_HOSTNAME         1

#define MEM_LIBC_MALLOC             0
#define MEM_ALIGNMENT               4
#define MEM_SIZE                    4000
#define MEMP_NUM_TCP_PCB            5
#define MEMP_NUM_TCP_PCB_LISTEN     1
#define MEMP_NUM_TCP_SEG            32
#define MEMP_NUM_UDP_PCB            6
#define MEMP_NUM_ARP_QUEUE          10
#define MEMP_NUM_SYS_TIMEOUT        10
#define PBUF_POOL_SIZE              24

#define LWIP_CHKSUM_ALGORITHM       3
#define LWIP_TCP_KEEPALIVE          1

#define MEM_STATS                   0
#define MEMP_STATS                  0
#define SYS_STATS                   0
#define LINK_STATS                  0

#define LWIP_DEBUG                  0

#endif /* _LWIPOPTS_H */
