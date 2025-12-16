#include "cshark.h"

void inspect_session(void) {
    if (current_session.count == 0) {
        printf("\n[C-Shark] No packets in last session. Run a capture first!\n");
        return;
    }
    
    printf("\n═══════════════════════════════════════════════════════════\n");
    printf("[C-Shark] Last Session Summary - %d packets captured\n", current_session.count);
    printf("═══════════════════════════════════════════════════════════\n\n");
    
    // Display summary of all packets
    for (int i = 0; i < current_session.count && i < 50; i++) {
        StoredPacket *sp = &current_session.packets[i];
        struct ether_header *eth = (struct ether_header *)sp->data;
        u_int16_t ether_type = ntohs(eth->ether_type);
        
        printf("Packet #%d | Time: %ld.%06ld | Len: %u | ",
               sp->id, sp->timestamp.tv_sec, sp->timestamp.tv_usec, sp->length);
        
        if (ether_type == ETHERTYPE_IP) {
            struct ip *iph = (struct ip *)(sp->data + sizeof(struct ether_header));
            char src[INET_ADDRSTRLEN], dst[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &(iph->ip_src), src, INET_ADDRSTRLEN);
            inet_ntop(AF_INET, &(iph->ip_dst), dst, INET_ADDRSTRLEN);
            printf("IPv4: %s -> %s", src, dst);
            
            if (iph->ip_p == IPPROTO_TCP) {
                struct tcphdr *tcp = (struct tcphdr *)(sp->data + sizeof(struct ether_header) + (iph->ip_hl * 4));
                printf(" | TCP %d->%d", ntohs(tcp->th_sport), ntohs(tcp->th_dport));
            } else if (iph->ip_p == IPPROTO_UDP) {
                struct udphdr *udp = (struct udphdr *)(sp->data + sizeof(struct ether_header) + (iph->ip_hl * 4));
                printf(" | UDP %d->%d", ntohs(udp->uh_sport), ntohs(udp->uh_dport));
            }
        } else if (ether_type == ETHERTYPE_IPV6) {
            printf("IPv6");
        } else if (ether_type == ETHERTYPE_ARP) {
            printf("ARP");
        }
        
        printf("\n");
    }
    
    if (current_session.count > 50) {
        printf("... (%d more packets)\n", current_session.count - 50);
    }
    
    printf("\n");
    printf("Enter Packet ID to inspect in detail (or 0 to return): ");
    
    int packet_id;
    if (scanf("%d", &packet_id) != 1) {
        while (getchar() != '\n');
        return;
    }
    while (getchar() != '\n');
    
    if (packet_id == 0) {
        return;
    }
    
    inspect_packet_detail(packet_id);
}

void inspect_packet_detail(int packet_id) {
    // Find packet with given ID
    StoredPacket *sp = NULL;
    for (int i = 0; i < current_session.count; i++) {
        if (current_session.packets[i].id == packet_id) {
            sp = &current_session.packets[i];
            break;
        }
    }
    
    if (sp == NULL) {
        printf("\n[C-Shark] Packet #%d not found in session!\n", packet_id);
        return;
    }
    
    printf("\n");
    printf("═══════════════════════════════════════════════════════════\n");
    printf("         DETAILED PACKET INSPECTION - Packet #%d\n", packet_id);
    printf("═══════════════════════════════════════════════════════════\n");
    printf("Timestamp: %ld.%06ld\n", sp->timestamp.tv_sec, sp->timestamp.tv_usec);
    printf("Length: %u bytes\n", sp->length);
    printf("═══════════════════════════════════════════════════════════\n\n");
    
    // Print full packet hex dump
    printf("FULL PACKET HEX DUMP:\n");
    printf("───────────────────────────────────────────────────────────\n");
    print_full_hex_dump(sp->data, sp->length);
    printf("\n");
    
    // Layer-by-layer analysis
    printf("LAYER-BY-LAYER ANALYSIS:\n");
    printf("───────────────────────────────────────────────────────────\n");
    
    struct ether_header *eth = (struct ether_header *)sp->data;
    u_int16_t ether_type = ntohs(eth->ether_type);
    
    // Ethernet Header
    printf("\n[LAYER 2 - ETHERNET HEADER]\n");
    printf("Destination MAC: %s\n", format_mac(eth->ether_dhost));
    printf("Source MAC:      %s\n", format_mac(eth->ether_shost));
    printf("EtherType:       0x%04X ", ether_type);
    if (ether_type == ETHERTYPE_IP) printf("(IPv4)\n");
    else if (ether_type == ETHERTYPE_IPV6) printf("(IPv6)\n");
    else if (ether_type == ETHERTYPE_ARP) printf("(ARP)\n");
    else printf("(Unknown)\n");
    
    // Network Layer
    if (ether_type == ETHERTYPE_IP) {
        struct ip *iph = (struct ip *)(sp->data + sizeof(struct ether_header));
        char src[INET_ADDRSTRLEN], dst[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(iph->ip_src), src, INET_ADDRSTRLEN);
        inet_ntop(AF_INET, &(iph->ip_dst), dst, INET_ADDRSTRLEN);
        
        printf("\n[LAYER 3 - IPv4 HEADER]\n");
        printf("Version:         %d\n", iph->ip_v);
        printf("Header Length:   %d bytes\n", iph->ip_hl * 4);
        printf("Type of Service: 0x%02X\n", iph->ip_tos);
        printf("Total Length:    %d bytes\n", ntohs(iph->ip_len));
        printf("Identification:  0x%04X\n", ntohs(iph->ip_id));
        printf("Flags:           0x%04X\n", ntohs(iph->ip_off) >> 13);
        printf("Fragment Offset: %d\n", ntohs(iph->ip_off) & 0x1FFF);
        printf("Time to Live:    %d\n", iph->ip_ttl);
        printf("Protocol:        %d ", iph->ip_p);
        if (iph->ip_p == IPPROTO_TCP) printf("(TCP)\n");
        else if (iph->ip_p == IPPROTO_UDP) printf("(UDP)\n");
        else if (iph->ip_p == IPPROTO_ICMP) printf("(ICMP)\n");
        else printf("(Unknown)\n");
        printf("Header Checksum: 0x%04X\n", ntohs(iph->ip_sum));
        printf("Source IP:       %s\n", src);
        printf("Destination IP:  %s\n", dst);
        
        // Transport Layer
        int ip_hlen = iph->ip_hl * 4;
        if (iph->ip_p == IPPROTO_TCP) {
            struct tcphdr *tcp = (struct tcphdr *)(sp->data + sizeof(struct ether_header) + ip_hlen);
            printf("\n[LAYER 4 - TCP HEADER]\n");
            printf("Source Port:     %d\n", ntohs(tcp->th_sport));
            printf("Destination Port:%d\n", ntohs(tcp->th_dport));
            printf("Sequence Number: %u\n", ntohl(tcp->th_seq));
            printf("Ack Number:      %u\n", ntohl(tcp->th_ack));
            printf("Data Offset:     %d bytes\n", tcp->th_off * 4);
            printf("Flags:           0x%02X [", tcp->th_flags);
            if (tcp->th_flags & TH_FIN) printf("FIN ");
            if (tcp->th_flags & TH_SYN) printf("SYN ");
            if (tcp->th_flags & TH_RST) printf("RST ");
            if (tcp->th_flags & TH_PUSH) printf("PSH ");
            if (tcp->th_flags & TH_ACK) printf("ACK ");
            if (tcp->th_flags & TH_URG) printf("URG ");
            printf("]\n");
            printf("Window Size:     %d\n", ntohs(tcp->th_win));
            printf("Checksum:        0x%04X\n", ntohs(tcp->th_sum));
            printf("Urgent Pointer:  %d\n", ntohs(tcp->th_urp));
            
            // Payload
            int total_hlen = sizeof(struct ether_header) + ip_hlen + (tcp->th_off * 4);
            if (sp->length > total_hlen) {
                printf("\n[LAYER 7 - PAYLOAD]\n");
                printf("Payload Length:  %d bytes\n", sp->length - total_hlen);
                printf("Data:\n");
                print_full_hex_dump(sp->data + total_hlen, sp->length - total_hlen);
            }
        } else if (iph->ip_p == IPPROTO_UDP) {
            struct udphdr *udp = (struct udphdr *)(sp->data + sizeof(struct ether_header) + ip_hlen);
            printf("\n[LAYER 4 - UDP HEADER]\n");
            printf("Source Port:     %d\n", ntohs(udp->uh_sport));
            printf("Destination Port:%d\n", ntohs(udp->uh_dport));
            printf("Length:          %d bytes\n", ntohs(udp->uh_ulen));
            printf("Checksum:        0x%04X\n", ntohs(udp->uh_sum));
            
            // Payload
            int total_hlen = sizeof(struct ether_header) + ip_hlen + sizeof(struct udphdr);
            if (sp->length > total_hlen) {
                printf("\n[LAYER 7 - PAYLOAD]\n");
                printf("Payload Length:  %d bytes\n", sp->length - total_hlen);
                printf("Data:\n");
                print_full_hex_dump(sp->data + total_hlen, sp->length - total_hlen);
            }
        }
    } else if (ether_type == ETHERTYPE_IPV6) {
        struct ip6_hdr *ipv6 = (struct ip6_hdr *)(sp->data + sizeof(struct ether_header));
        char src[INET6_ADDRSTRLEN], dst[INET6_ADDRSTRLEN];
        inet_ntop(AF_INET6, &(ipv6->ip6_src), src, INET6_ADDRSTRLEN);
        inet_ntop(AF_INET6, &(ipv6->ip6_dst), dst, INET6_ADDRSTRLEN);
        
        printf("\n[LAYER 3 - IPv6 HEADER]\n");
        printf("Version:         %d\n", (ntohl(ipv6->ip6_flow) >> 28) & 0xF);
        printf("Traffic Class:   %d\n", (ntohl(ipv6->ip6_flow) >> 20) & 0xFF);
        printf("Flow Label:      0x%05X\n", ntohl(ipv6->ip6_flow) & 0xFFFFF);
        printf("Payload Length:  %d bytes\n", ntohs(ipv6->ip6_plen));
        printf("Next Header:     %d\n", ipv6->ip6_nxt);
        printf("Hop Limit:       %d\n", ipv6->ip6_hlim);
        printf("Source IP:       %s\n", src);
        printf("Destination IP:  %s\n", dst);
    } else if (ether_type == ETHERTYPE_ARP) {
        struct arphdr *arp = (struct arphdr *)(sp->data + sizeof(struct ether_header));
        printf("\n[LAYER 3 - ARP HEADER]\n");
        printf("Hardware Type:   %d\n", ntohs(arp->ar_hrd));
        printf("Protocol Type:   0x%04X\n", ntohs(arp->ar_pro));
        printf("Hardware Length: %d\n", arp->ar_hln);
        printf("Protocol Length: %d\n", arp->ar_pln);
        printf("Operation:       %d ", ntohs(arp->ar_op));
        if (ntohs(arp->ar_op) == ARPOP_REQUEST) printf("(Request)\n");
        else if (ntohs(arp->ar_op) == ARPOP_REPLY) printf("(Reply)\n");
        else printf("(Unknown)\n");
    }
    
    printf("\n═══════════════════════════════════════════════════════════\n");
}
