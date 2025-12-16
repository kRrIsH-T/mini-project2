#include "cshark.h"

void signal_handler(int signum) {
    if (signum == SIGINT) {
        stop_capture = 1;
        printf("\n\n[C-Shark] Capture stopped. Returning to main menu...\n");
        fflush(stdout);
    }
}

void start_capture(const char *device, const char *filter_exp) {
    char errbuf[PCAP_ERRBUF_SIZE];
    pcap_t *handle;
    struct bpf_program fp;
    bpf_u_int32 net, mask;
    
    // Free previous session
    free_session();
    init_session();
    
    // Reset packet counter
    packet_counter = 0;
    stop_capture = 0;
    
    // Get network info
    if (pcap_lookupnet(device, &net, &mask, errbuf) == -1) {
        fprintf(stderr, "[C-Shark] Warning: Couldn't get netmask for device %s: %s\n", device, errbuf);
        net = 0;
        mask = 0;
    }
    
    // Open device for capture
    handle = pcap_open_live(device, SNAP_LEN, 1, TIMEOUT_MS, errbuf);
    if (handle == NULL) {
        fprintf(stderr, "[C-Shark] Error opening device %s: %s\n", device, errbuf);
        return;
    }
    
    // Compile and apply filter if provided
    if (filter_exp != NULL) {
        if (pcap_compile(handle, &fp, filter_exp, 0, net) == -1) {
            fprintf(stderr, "[C-Shark] Error compiling filter: %s\n", pcap_geterr(handle));
            pcap_close(handle);
            return;
        }
        
        if (pcap_setfilter(handle, &fp) == -1) {
            fprintf(stderr, "[C-Shark] Error setting filter: %s\n", pcap_geterr(handle));
            pcap_freecode(&fp);
            pcap_close(handle);
            return;
        }
        
        printf("\n[C-Shark] Filter applied: %s\n", filter_exp);
        pcap_freecode(&fp);
    }
    
    printf("[C-Shark] Starting capture on %s...\n", device);
    printf("[C-Shark] Press Ctrl+C to stop capturing | Press Ctrl+D to exit C-Shark\n");
    printf("─────────────────────────────────────────────────────────────────\n\n");
    
    // Set pcap to non-blocking mode for better signal responsiveness
    if (pcap_setnonblock(handle, 1, errbuf) == -1) {
        fprintf(stderr, "[C-Shark] Warning: Couldn't set non-blocking mode: %s\n", errbuf);
    }
    
    // Start packet capture loop
    while (!stop_capture) {
        int result = pcap_dispatch(handle, 1, packet_handler, NULL);
        if (result == -1) {
            fprintf(stderr, "[C-Shark] Error reading packets: %s\n", pcap_geterr(handle));
            break;
        }
        // Small delay to allow signal handling
        usleep(1000); // 1ms delay
    }
    
    // Cleanup
    pcap_close(handle);
    
    printf("\n[C-Shark] Captured %d packets in this session.\n", current_session.count);
    fflush(stdout);
}

void packet_handler(u_char *args, const struct pcap_pkthdr *header, const u_char *packet) {
    packet_counter++;
    
    // Store packet
    store_packet(header, packet);
    
    // Analyze and display packet
    analyze_packet(packet_counter, header, packet);
    
    printf("\n");
}
