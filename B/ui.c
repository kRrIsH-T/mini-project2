#include "cshark.h"

void print_banner(void) {
    printf("\n");
    printf("  ╔═══════════════════════════════════════════════╗\n");
    printf("  ║   [C-Shark] The Command-Line Packet Predator ║\n");
    printf("  ╚═══════════════════════════════════════════════╝\n");
    printf("\n");
}

void print_main_menu(const char *interface) {
    printf("\n");
    printf("═══════════════════════════════════════════════════════════\n");
    printf("[C-Shark] Interface '%s' selected. What's next?\n", interface);
    printf("═══════════════════════════════════════════════════════════\n");
    printf("1. Start Sniffing (All Packets)\n");
    printf("2. Start Sniffing (With Filters)\n");
    printf("3. Inspect Last Session\n");
    printf("4. Exit C-Shark (or press Ctrl+D)\n");
    printf("═══════════════════════════════════════════════════════════\n");
}

int get_menu_choice(void) {
    int choice;
    printf("Enter your choice (1-4): ");
    fflush(stdout);
    
    if (scanf("%d", &choice) != 1) {
        // Check for EOF (Ctrl+D)
        if (feof(stdin)) {
            return -2; // Special code for EOF
        }
        while (getchar() != '\n');
        return -1;
    }
    while (getchar() != '\n');
    return choice;
}
