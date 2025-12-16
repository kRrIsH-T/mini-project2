#ifndef CSHARK_H
#define CSHARK_H

#include <pcap.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <ctype.h>
#include <arpa/inet.h>
#include <net/ethernet.h>
#include <netinet/ip.h>
#include <netinet/ip6.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <netinet/ip_icmp.h>
#include <net/if_arp.h>

// Configuration
#define MAX_PACKETS 10000
#define SNAP_LEN 65535
#define TIMEOUT_MS 1000

// Packet storage structure
typedef struct {
    int id;
    struct timeval timestamp;
    u_int length;
    u_char *data;
} StoredPacket;

// Session management
typedef struct {
    StoredPacket packets[MAX_PACKETS];
    int count;
} Session;

// Global session
extern Session current_session;
extern volatile sig_atomic_t stop_capture;
extern int packet_counter;

// Function prototypes

// Interface management
void list_devices(pcap_if_t **alldevs);
char* select_interface(pcap_if_t *alldevs);

// Menu and UI
void print_banner(void);
void print_main_menu(const char *interface);
int get_menu_choice(void);

// Packet capture
void start_capture(const char *device, const char *filter_exp);
void packet_handler(u_char *args, const struct pcap_pkthdr *header, const u_char *packet);
void signal_handler(int signum);

// Session management
void init_session(void);
void free_session(void);
void store_packet(const struct pcap_pkthdr *header, const u_char *packet);

// Packet analysis
void analyze_packet(int packet_id, const struct pcap_pkthdr *header, const u_char *packet);
void print_ethernet_header(const u_char *packet);
void print_ip_header(const u_char *packet, int eth_header_len);
void print_ipv6_header(const u_char *packet, int eth_header_len);
void print_arp_header(const u_char *packet, int eth_header_len);
void print_tcp_header(const u_char *packet, int ip_header_len, int eth_header_len);
void print_udp_header(const u_char *packet, int ip_header_len, int eth_header_len);
void print_payload(const u_char *packet, int total_headers_len, int packet_len, int src_port, int dst_port);

// Inspection
void inspect_session(void);
void inspect_packet_detail(int packet_id);

// Utilities
void print_hex_dump(const u_char *data, int length, int max_bytes);
void print_full_hex_dump(const u_char *data, int length);
const char* get_protocol_name(int src_port, int dst_port);
const char* format_mac(const u_char *mac);
const char* format_ipv6(const struct in6_addr *addr);

#endif // CSHARK_H
