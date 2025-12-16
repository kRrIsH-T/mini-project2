#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <string.h>
#include <unistd.h>

#define MAX_SHOP_CAPACITY 25
#define MAX_SOFA_SEATS 4
#define NUM_OVENS 4
#define NUM_CHEFS 4
#define MAX_CUSTOMERS 1000

typedef enum {
    OUTSIDE,
    ENTERING,
    ON_SOFA,
    WAITING_FOR_CAKE,
    WAITING_TO_PAY,
    DONE
} CustomerState;

typedef struct {
    int id;
    int arrival_time;
    int chef_id;
    CustomerState state;
    int action_complete_time;
} Customer;

typedef struct {
    int id;
    int busy_until;
    int serving_customer;
    int is_baking;
} Chef;

// Global state
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t tick = PTHREAD_COND_INITIALIZER;

sem_t shop_capacity;
sem_t sofa_seats;
sem_t ovens;

int current_time = 0;
int running = 1;

Customer customers[MAX_CUSTOMERS];
int num_customers = 0;
Chef chefs[NUM_CHEFS];

int cake_queue[MAX_CUSTOMERS];
int cake_queue_size = 0;
int payment_queue[MAX_CUSTOMERS];
int payment_queue_size = 0;

void enqueue(int *queue, int *size, int val) {
    queue[(*size)++] = val;
}

int dequeue(int *queue, int *size) {
    if (*size == 0) return -1;
    int val = queue[0];
    for (int i = 0; i < *size - 1; i++) {
        queue[i] = queue[i + 1];
    }
    (*size)--;
    return val;
}

void* customer_thread(void* arg) {
    int idx = *(int*)arg;
    Customer *c = &customers[idx];
    
    pthread_mutex_lock(&lock);
    
    // Wait for arrival time
    while (current_time < c->arrival_time) {
        pthread_cond_wait(&tick, &lock);
    }
    
    // Enter shop (capacity check)
    c->state = OUTSIDE;
    pthread_mutex_unlock(&lock);
    sem_wait(&shop_capacity);
    pthread_mutex_lock(&lock);
    
    printf("%d Customer %d enters\n", current_time, c->id);
    fflush(stdout);
    c->state = ENTERING;
    c->action_complete_time = current_time + 1;
    
    // Wait 1 second
    while (current_time < c->action_complete_time) {
        pthread_cond_wait(&tick, &lock);
    }
    
    // Sit on sofa
    pthread_mutex_unlock(&lock);
    sem_wait(&sofa_seats);
    pthread_mutex_lock(&lock);
    
    printf("%d Customer %d sits on sofa\n", current_time, c->id);
    fflush(stdout);
    c->state = ON_SOFA;
    c->action_complete_time = current_time + 1;
    
    // Wait 1 second
    while (current_time < c->action_complete_time) {
        pthread_cond_wait(&tick, &lock);
    }
    
    // Request cake
    printf("%d Customer %d requests a cake\n", current_time, c->id);
    fflush(stdout);
    enqueue(cake_queue, &cake_queue_size, idx);
    c->state = WAITING_FOR_CAKE;
    pthread_cond_broadcast(&tick);
    
    // Wait for baking to complete
    while (c->state == WAITING_FOR_CAKE) {
        pthread_cond_wait(&tick, &lock);
    }
    
    // Release sofa
    sem_post(&sofa_seats);
    
    // Wait for payment to complete
    while (c->state == WAITING_TO_PAY) {
        pthread_cond_wait(&tick, &lock);
    }
    
    // Leave
    printf("%d Customer %d leaves with cake\n", current_time, c->id);
    fflush(stdout);
    sem_post(&shop_capacity);
    
    pthread_mutex_unlock(&lock);
    return NULL;
}

void* chef_thread(void* arg) {
    Chef *chef = (Chef*)arg;
    
    pthread_mutex_lock(&lock);
    
    while (running) {
        // Check if task completed
        if (chef->busy_until != -1 && current_time >= chef->busy_until) {
            if (chef->is_baking) {
                printf("%d Chef %d bakes for Customer %d\n", 
                       chef->busy_until, chef->id, 
                       customers[chef->serving_customer].id);
                fflush(stdout);
                
                customers[chef->serving_customer].state = WAITING_TO_PAY;
                enqueue(payment_queue, &payment_queue_size, chef->serving_customer);
                sem_post(&ovens);
            } else {
                printf("%d Chef %d accepts payment from Customer %d\n",
                       chef->busy_until, chef->id,
                       customers[chef->serving_customer].id);
                fflush(stdout);
                
                customers[chef->serving_customer].state = DONE;
            }
            
            chef->busy_until = -1;
            pthread_cond_broadcast(&tick);
        }
        
        // Take new work if free
        if (chef->busy_until == -1) {
            if (payment_queue_size > 0) {
                int idx = dequeue(payment_queue, &payment_queue_size);
                chef->serving_customer = idx;
                chef->busy_until = current_time + 2;
                chef->is_baking = 0;
                customers[idx].chef_id = chef->id;
            } else if (cake_queue_size > 0 && sem_trywait(&ovens) == 0) {
                int idx = dequeue(cake_queue, &cake_queue_size);
                chef->serving_customer = idx;
                chef->busy_until = current_time + 2;
                chef->is_baking = 1;
                customers[idx].chef_id = chef->id;
            }
        }
        
        pthread_cond_wait(&tick, &lock);
    }
    
    pthread_mutex_unlock(&lock);
    return NULL;
}

int main() {
    char line[256];
    
    // Initialize semaphores
    sem_init(&shop_capacity, 0, MAX_SHOP_CAPACITY);
    sem_init(&sofa_seats, 0, MAX_SOFA_SEATS);
    sem_init(&ovens, 0, NUM_OVENS);
    
    // Read input
    while (fgets(line, sizeof(line), stdin)) {
        if (strstr(line, "<EOF>")) break;
        
        int arrival, id;
        if (sscanf(line, "%d Customer %d", &arrival, &id) == 2) {
            customers[num_customers].id = id;
            customers[num_customers].arrival_time = arrival;
            customers[num_customers].state = OUTSIDE;
            customers[num_customers].chef_id = -1;
            customers[num_customers].action_complete_time = -1;
            num_customers++;
        }
    }
    
    if (num_customers == 0) return 1;
    
    // Initialize chefs
    for (int i = 0; i < NUM_CHEFS; i++) {
        chefs[i].id = i + 1;
        chefs[i].busy_until = -1;
        chefs[i].serving_customer = -1;
    }
    
    // Start threads
    pthread_t chef_threads[NUM_CHEFS];
    for (int i = 0; i < NUM_CHEFS; i++) {
        pthread_create(&chef_threads[i], NULL, chef_thread, &chefs[i]);
    }
    
    pthread_t customer_threads[MAX_CUSTOMERS];
    int indices[MAX_CUSTOMERS];
    for (int i = 0; i < num_customers; i++) {
        indices[i] = i;
        pthread_create(&customer_threads[i], NULL, customer_thread, &indices[i]);
    }
    
    // Time loop
    pthread_mutex_lock(&lock);
    current_time = customers[0].arrival_time;
    
    int max_time = current_time + 200;
    
    while (current_time <= max_time) {
        pthread_cond_broadcast(&tick);
        pthread_mutex_unlock(&lock);
        sleep(1);  // Sleep for 1 second per time unit
        pthread_mutex_lock(&lock);
        
        // Check if done
        int done = 1;
        for (int i = 0; i < num_customers; i++) {
            if (customers[i].state != DONE) {
                done = 0;
                break;
            }
        }
        if (done) break;
        
        current_time++;
    }
    
    running = 0;
    pthread_cond_broadcast(&tick);
    pthread_mutex_unlock(&lock);
    
    // Cleanup
    for (int i = 0; i < num_customers; i++) {
        pthread_join(customer_threads[i], NULL);
    }
    
    for (int i = 0; i < NUM_CHEFS; i++) {
        pthread_cancel(chef_threads[i]);
    }
    
    sem_destroy(&shop_capacity);
    sem_destroy(&sofa_seats);
    sem_destroy(&ovens);
    
    return 0;
}
