#include "cshark.h"

void init_session(void) {
    memset(&current_session, 0, sizeof(Session));
}

void free_session(void) {
    for (int i = 0; i < current_session.count; i++) {
        if (current_session.packets[i].data != NULL) {
            free(current_session.packets[i].data);
            current_session.packets[i].data = NULL;
        }
    }
    current_session.count = 0;
}

void store_packet(const struct pcap_pkthdr *header, const u_char *packet) {
    if (current_session.count >= MAX_PACKETS) {
        return; // Session full
    }
    
    StoredPacket *sp = &current_session.packets[current_session.count];
    
    sp->id = packet_counter;
    sp->timestamp = header->ts;
    sp->length = header->len;
    
    // Allocate and copy packet data
    sp->data = (u_char *)malloc(header->len);
    if (sp->data != NULL) {
        memcpy(sp->data, packet, header->len);
        current_session.count++;
    }
}
