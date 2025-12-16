#include "cshark.h"

void list_devices(pcap_if_t **alldevs) {
    char errbuf[PCAP_ERRBUF_SIZE];
    pcap_if_t *dev;
    int i = 0;
    
    printf("[C-Shark] Searching for available interfaces... ");
    fflush(stdout);
    
    if (pcap_findalldevs(alldevs, errbuf) == -1) {
        fprintf(stderr, "\n[C-Shark] Error finding devices: %s\n", errbuf);
        exit(1);
    }
    
    printf("Found!\n\n");
    
    for (dev = *alldevs; dev != NULL; dev = dev->next) {
        printf("%d. %s", ++i, dev->name);
        if (dev->description) {
            printf(" (%s)", dev->description);
        }
        printf("\n");
    }
    
    if (i == 0) {
        fprintf(stderr, "\n[C-Shark] No interfaces found! Make sure you have the necessary permissions.\n");
        exit(1);
    }
}

char* select_interface(pcap_if_t *alldevs) {
    int choice, count = 0;
    pcap_if_t *dev;
    
    // Count all devices
    for (dev = alldevs; dev != NULL; dev = dev->next) {
        count++;
    }
    
    printf("\nSelect an interface to sniff (1-%d): ", count);
    if (scanf("%d", &choice) != 1 || choice < 1 || choice > count) {
        return NULL;
    }
    while (getchar() != '\n'); // Clear input buffer
    
    // Get selected device
    int current = 0;
    for (dev = alldevs; dev != NULL; dev = dev->next) {
        current++;
        if (current == choice) {
            break;
        }
    }
    
    if (dev == NULL) {
        return NULL;
    }
    
    // Duplicate the device name before freeing alldevs
    return strdup(dev->name);
}
