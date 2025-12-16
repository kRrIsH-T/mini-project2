#include "cshark.h"

// Global variables
Session current_session = {0};
volatile sig_atomic_t stop_capture = 0;
int packet_counter = 0;

int main(int argc, char *argv[]) {
    pcap_if_t *alldevs = NULL;
    char *device = NULL;
    int choice;
    
    // Setup signal handlers
    signal(SIGINT, signal_handler);
    
    // Print banner
    print_banner();
    
    // List and select device
    list_devices(&alldevs);
    device = select_interface(alldevs);
    
    if (!device) {
        fprintf(stderr, "No device selected. Exiting.\n");
        pcap_freealldevs(alldevs);
        return 1;
    }
    
    // Main menu loop
    while (1) {
        print_main_menu(device);
        choice = get_menu_choice();
        
        // Handle EOF (Ctrl+D)
        if (choice == -2) {
            printf("\n\n[C-Shark] Ctrl+D detected. Swimming away... Goodbye!\n");
            free_session();
            pcap_freealldevs(alldevs);
            return 0;
        }
        
        switch (choice) {
            case 1:
                // Start sniffing all packets
                start_capture(device, NULL);
                break;
            case 2:
                // Start sniffing with filters
                printf("\n[C-Shark] Select filter:\n");
                printf("1. HTTP\n");
                printf("2. HTTPS\n");
                printf("3. DNS\n");
                printf("4. ARP\n");
                printf("5. TCP\n");
                printf("6. UDP\n");
                printf("Enter choice (1-6): ");
                
                int filter_choice;
                if (scanf("%d", &filter_choice) != 1) {
                    // Check for EOF (Ctrl+D)
                    if (feof(stdin)) {
                        printf("\n\n[C-Shark] Ctrl+D detected. Swimming away... Goodbye!\n");
                        free_session();
                        pcap_freealldevs(alldevs);
                        return 0;
                    }
                    while (getchar() != '\n');
                    printf("Invalid input!\n");
                    break;
                }
                while (getchar() != '\n');
                
                const char *filter = NULL;
                switch (filter_choice) {
                    case 1: filter = "tcp port 80"; break;
                    case 2: filter = "tcp port 443"; break;
                    case 3: filter = "udp port 53"; break;
                    case 4: filter = "arp"; break;
                    case 5: filter = "tcp"; break;
                    case 6: filter = "udp"; break;
                    default: printf("Invalid filter choice!\n"); continue;
                }
                
                start_capture(device, filter);
                break;
            case 3:
                // Inspect last session
                inspect_session();
                break;
            case 4:
                // Exit
                printf("\n[C-Shark] Swimming away... Goodbye!\n");
                free_session();
                pcap_freealldevs(alldevs);
                return 0;
            default:
                printf("Invalid choice! Please try again.\n");
        }
    }
    
    return 0;
}
