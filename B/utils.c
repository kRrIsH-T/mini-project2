#include "cshark.h"

void print_hex_dump(const u_char *data, int length, int max_bytes) {
    int bytes_to_print = (length < max_bytes) ? length : max_bytes;
    
    for (int i = 0; i < bytes_to_print; i += 16) {
        // Print hex values
        for (int j = 0; j < 16 && (i + j) < bytes_to_print; j++) {
            printf("%02X ", data[i + j]);
        }
        
        // Pad if less than 16 bytes in this row
        for (int j = bytes_to_print - i; j < 16 && j >= 0; j++) {
            printf("   ");
        }
        
        // Print ASCII representation
        for (int j = 0; j < 16 && (i + j) < bytes_to_print; j++) {
            char c = data[i + j];
            printf("%c", isprint(c) ? c : '.');
        }
        
        printf("\n");
    }
}

void print_full_hex_dump(const u_char *data, int length) {
    for (int i = 0; i < length; i += 16) {
        // Print offset
        printf("%04X:  ", i);
        
        // Print hex values
        for (int j = 0; j < 16; j++) {
            if (i + j < length) {
                printf("%02X ", data[i + j]);
            } else {
                printf("   ");
            }
            
            if (j == 7) printf(" "); // Extra space in middle
        }
        
        printf(" ");
        
        // Print ASCII representation
        for (int j = 0; j < 16 && (i + j) < length; j++) {
            char c = data[i + j];
            printf("%c", isprint(c) ? c : '.');
        }
        
        printf("\n");
    }
}

const char* get_protocol_name(int src_port, int dst_port) {
    if (src_port == 80 || dst_port == 80) {
        return "HTTP";
    } else if (src_port == 443 || dst_port == 443) {
        return "HTTPS/TLS";
    } else if (src_port == 53 || dst_port == 53) {
        return "DNS";
    } else if (src_port == 21 || dst_port == 21) {
        return "FTP";
    } else if (src_port == 22 || dst_port == 22) {
        return "SSH";
    } else if (src_port == 25 || dst_port == 25) {
        return "SMTP";
    } else if (src_port == 110 || dst_port == 110) {
        return "POP3";
    } else if (src_port == 143 || dst_port == 143) {
        return "IMAP";
    } else {
        return "Unknown";
    }
}

const char* format_mac(const u_char *mac) {
    static char mac_str[18];
    snprintf(mac_str, sizeof(mac_str), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return mac_str;
}

const char* format_ipv6(const struct in6_addr *addr) {
    static char ipv6_str[INET6_ADDRSTRLEN];
    inet_ntop(AF_INET6, addr, ipv6_str, INET6_ADDRSTRLEN);
    return ipv6_str;
}
