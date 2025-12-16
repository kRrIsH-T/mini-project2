#include "cshark.h"

void analyze_packet(int packet_id, const struct pcap_pkthdr *header, const u_char *packet) {
    struct ether_header *eth_header;
    u_int16_t ether_type;
    
    printf("─────────────────────────────────────────────────────────────────\n");
    printf("Packet #%d | Timestamp: %ld.%06ld | Length: %u bytes\n",
           packet_id, header->ts.tv_sec, header->ts.tv_usec, header->len);
    
    // Layer 2: Ethernet
    print_ethernet_header(packet);
    
    eth_header = (struct ether_header *)packet;
    ether_type = ntohs(eth_header->ether_type);
    
    // Layer 3: Network layer based on EtherType
    if (ether_type == ETHERTYPE_IP) {
        print_ip_header(packet, sizeof(struct ether_header));
    } else if (ether_type == ETHERTYPE_IPV6) {
        print_ipv6_header(packet, sizeof(struct ether_header));
    } else if (ether_type == ETHERTYPE_ARP) {
        print_arp_header(packet, sizeof(struct ether_header));
    }
}

void print_ethernet_header(const u_char *packet) {
    struct ether_header *eth_header = (struct ether_header *)packet;
    u_int16_t ether_type = ntohs(eth_header->ether_type);
    
    printf("L2 (Ethernet): Dst MAC: %s | Src MAC: %s | ",
           format_mac(eth_header->ether_dhost),
           format_mac(eth_header->ether_shost));
    
    if (ether_type == ETHERTYPE_IP) {
        printf("EtherType: IPv4 (0x%04X)\n", ether_type);
    } else if (ether_type == ETHERTYPE_IPV6) {
        printf("EtherType: IPv6 (0x%04X)\n", ether_type);
    } else if (ether_type == ETHERTYPE_ARP) {
        printf("EtherType: ARP (0x%04X)\n", ether_type);
    } else {
        printf("EtherType: Unknown (0x%04X)\n", ether_type);
    }
}

void print_ip_header(const u_char *packet, int eth_header_len) {
    struct ip *ip_header = (struct ip *)(packet + eth_header_len);
    char src_ip[INET_ADDRSTRLEN], dst_ip[INET_ADDRSTRLEN];
    
    inet_ntop(AF_INET, &(ip_header->ip_src), src_ip, INET_ADDRSTRLEN);
    inet_ntop(AF_INET, &(ip_header->ip_dst), dst_ip, INET_ADDRSTRLEN);
    
    printf("L3 (IPv4): Src IP: %s | Dst IP: %s | ", src_ip, dst_ip);
    
    if (ip_header->ip_p == IPPROTO_TCP) {
        printf("Protocol: TCP (%d) | ", ip_header->ip_p);
    } else if (ip_header->ip_p == IPPROTO_UDP) {
        printf("Protocol: UDP (%d) | ", ip_header->ip_p);
    } else if (ip_header->ip_p == IPPROTO_ICMP) {
        printf("Protocol: ICMP (%d) | ", ip_header->ip_p);
    } else {
        printf("Protocol: Unknown (%d) | ", ip_header->ip_p);
    }
    
    printf("TTL: %d\n", ip_header->ip_ttl);
    printf("           ID: 0x%04X | Total Length: %d | Header Length: %d bytes\n",
           ntohs(ip_header->ip_id), ntohs(ip_header->ip_len), ip_header->ip_hl * 4);
    
    u_short flags = ntohs(ip_header->ip_off) >> 13;
    printf("           Flags: [");
    if (flags & 0x02) printf("DF ");
    if (flags & 0x01) printf("MF ");
    printf("]\n");
    
    // Layer 4: Transport layer
    int ip_hlen = ip_header->ip_hl * 4;
    if (ip_header->ip_p == IPPROTO_TCP) {
        print_tcp_header(packet, ip_hlen, eth_header_len);
    } else if (ip_header->ip_p == IPPROTO_UDP) {
        print_udp_header(packet, ip_hlen, eth_header_len);
    }
}

void print_ipv6_header(const u_char *packet, int eth_header_len) {
    struct ip6_hdr *ipv6_header = (struct ip6_hdr *)(packet + eth_header_len);
    char src_ip[INET6_ADDRSTRLEN], dst_ip[INET6_ADDRSTRLEN];
    
    inet_ntop(AF_INET6, &(ipv6_header->ip6_src), src_ip, INET6_ADDRSTRLEN);
    inet_ntop(AF_INET6, &(ipv6_header->ip6_dst), dst_ip, INET6_ADDRSTRLEN);
    
    printf("L3 (IPv6): Src IP: %s | Dst IP: %s\n", src_ip, dst_ip);
    printf("           Next Header: ");
    
    if (ipv6_header->ip6_nxt == IPPROTO_TCP) {
        printf("TCP (%d) | ", ipv6_header->ip6_nxt);
    } else if (ipv6_header->ip6_nxt == IPPROTO_UDP) {
        printf("UDP (%d) | ", ipv6_header->ip6_nxt);
    } else {
        printf("Unknown (%d) | ", ipv6_header->ip6_nxt);
    }
    
    printf("Hop Limit: %d | Traffic Class: %d | Flow Label: 0x%05X | Payload Length: %d\n",
           ipv6_header->ip6_hlim,
           (ntohl(ipv6_header->ip6_flow) >> 20) & 0xFF,
           ntohl(ipv6_header->ip6_flow) & 0xFFFFF,
           ntohs(ipv6_header->ip6_plen));
    
    // Layer 4: Transport layer
    if (ipv6_header->ip6_nxt == IPPROTO_TCP) {
        print_tcp_header(packet, sizeof(struct ip6_hdr), eth_header_len);
    } else if (ipv6_header->ip6_nxt == IPPROTO_UDP) {
        print_udp_header(packet, sizeof(struct ip6_hdr), eth_header_len);
    }
}

void print_arp_header(const u_char *packet, int eth_header_len) {
    struct arphdr *arp_header = (struct arphdr *)(packet + eth_header_len);
    u_char *arp_data = (u_char *)(packet + eth_header_len + sizeof(struct arphdr));
    
    u_char *sender_mac = arp_data;
    u_char *sender_ip = arp_data + 6;
    u_char *target_mac = arp_data + 10;
    u_char *target_ip = arp_data + 16;
    
    printf("\nL3 (ARP): Operation: ");
    u_short op = ntohs(arp_header->ar_op);
    if (op == ARPOP_REQUEST) {
        printf("Request (1)");
    } else if (op == ARPOP_REPLY) {
        printf("Reply (2)");
    } else {
        printf("Unknown (%d)", op);
    }
    
    printf(" | Sender IP: %d.%d.%d.%d | Target IP: %d.%d.%d.%d\n",
           sender_ip[0], sender_ip[1], sender_ip[2], sender_ip[3],
           target_ip[0], target_ip[1], target_ip[2], target_ip[3]);
    
    printf("          Sender MAC: %02X:%02X:%02X:%02X:%02X:%02X | Target MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
           sender_mac[0], sender_mac[1], sender_mac[2], sender_mac[3], sender_mac[4], sender_mac[5],
           target_mac[0], target_mac[1], target_mac[2], target_mac[3], target_mac[4], target_mac[5]);
    
    printf("          HW Type: %d | Proto Type: 0x%04X | HW Len: %d | Proto Len: %d\n",
           ntohs(arp_header->ar_hrd), ntohs(arp_header->ar_pro),
           arp_header->ar_hln, arp_header->ar_pln);
}

void print_tcp_header(const u_char *packet, int ip_header_len, int eth_header_len) {
    struct tcphdr *tcp_header = (struct tcphdr *)(packet + eth_header_len + ip_header_len);
    
    int src_port = ntohs(tcp_header->th_sport);
    int dst_port = ntohs(tcp_header->th_dport);
    
    printf("L4 (TCP): Src Port: %d", src_port);
    if (src_port == 80) printf(" (HTTP)");
    else if (src_port == 443) printf(" (HTTPS)");
    else if (src_port == 53) printf(" (DNS)");
    
    printf(" | Dst Port: %d", dst_port);
    if (dst_port == 80) printf(" (HTTP)");
    else if (dst_port == 443) printf(" (HTTPS)");
    else if (dst_port == 53) printf(" (DNS)");
    
    printf(" | Seq: %u | Ack: %u | Flags: [",
           ntohl(tcp_header->th_seq), ntohl(tcp_header->th_ack));
    
    // Print flags
    int flag_count = 0;
    if (tcp_header->th_flags & TH_FIN) { if (flag_count++) printf(","); printf("FIN"); }
    if (tcp_header->th_flags & TH_SYN) { if (flag_count++) printf(","); printf("SYN"); }
    if (tcp_header->th_flags & TH_RST) { if (flag_count++) printf(","); printf("RST"); }
    if (tcp_header->th_flags & TH_PUSH) { if (flag_count++) printf(","); printf("PSH"); }
    if (tcp_header->th_flags & TH_ACK) { if (flag_count++) printf(","); printf("ACK"); }
    if (tcp_header->th_flags & TH_URG) { if (flag_count++) printf(","); printf("URG"); }
    
    printf("]\n");
    printf("          Window: %d | Checksum: 0x%04X | Header Length: %d bytes\n",
           ntohs(tcp_header->th_win), ntohs(tcp_header->th_sum), tcp_header->th_off * 4);
    
    // Print payload
    int total_headers = eth_header_len + ip_header_len + (tcp_header->th_off * 4);
    print_payload(packet, total_headers, -1, src_port, dst_port);
}

void print_udp_header(const u_char *packet, int ip_header_len, int eth_header_len) {
    struct udphdr *udp_header = (struct udphdr *)(packet + eth_header_len + ip_header_len);
    
    int src_port = ntohs(udp_header->uh_sport);
    int dst_port = ntohs(udp_header->uh_dport);
    
    printf("L4 (UDP): Src Port: %d", src_port);
    if (src_port == 53) printf(" (DNS)");
    
    printf(" | Dst Port: %d", dst_port);
    if (dst_port == 53) printf(" (DNS)");
    
    printf(" | Length: %d | Checksum: 0x%04X\n",
           ntohs(udp_header->uh_ulen), ntohs(udp_header->uh_sum));
    
    // Print payload
    int total_headers = eth_header_len + ip_header_len + sizeof(struct udphdr);
    print_payload(packet, total_headers, -1, src_port, dst_port);
}

void print_payload(const u_char *packet, int total_headers_len, int packet_len, int src_port, int dst_port) {
    const char *proto = get_protocol_name(src_port, dst_port);
    
    // Calculate payload length (we need actual packet length - pass it as parameter if available)
    // For now, we'll just show first 64 bytes if available
    const u_char *payload = packet + total_headers_len;
    
    printf("L7 (Payload): Identified as %s on port %d/%d\n", proto, src_port, dst_port);
    printf("Data (first 64 bytes):\n");
    print_hex_dump(payload, 256, 64); // Show first 64 bytes
}
