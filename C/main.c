#include "bakery.h"

int main() {
    init_synchronization();
    
    // Create chef threads
    Chef chefs[NUM_CHEFS];
    for (int i = 0; i < NUM_CHEFS; i++) {
        chefs[i].id = i + 1;
        pthread_create(&chefs[i].thread, NULL, chef_thread, &chefs[i]);
    }
    
    // Read customer input
    Customer customers[MAX_CAPACITY * 4]; // Allow more customers than capacity
    int num_customers = 0;
    
    char line[256];
    while (fgets(line, sizeof(line), stdin)) {
        // Check for EOF marker
        if (strstr(line, "<EOF>") != NULL || strstr(line, "EOF") != NULL) {
            break;
        }
        
        int timestamp, customer_id;
        char customer_word[20];
        
        if (sscanf(line, "%d %s %d", &timestamp, customer_word, &customer_id) == 3) {
            customers[num_customers].id = customer_id;
            customers[num_customers].arrival_time = timestamp;
            customers[num_customers].state = WAITING_TO_ENTER;
            customers[num_customers].chef_id = -1;
            num_customers++;
        }
    }
    
    // Create customer threads
    for (int i = 0; i < num_customers; i++) {
        pthread_create(&customers[i].thread, NULL, customer_thread, &customers[i]);
    }
    
    // Wait for all customers to finish
    for (int i = 0; i < num_customers; i++) {
        pthread_join(customers[i].thread, NULL);
    }
    
    // Cancel chef threads (they run indefinitely)
    for (int i = 0; i < NUM_CHEFS; i++) {
        pthread_cancel(chefs[i].thread);
    }
    
    cleanup_synchronization();
    
    return 0;
}
