#ifndef BAKERY_H
#define BAKERY_H

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

// Constants
#define MAX_CAPACITY 25
#define SOFA_CAPACITY 4
#define NUM_CHEFS 4
#define NUM_OVENS 4

// Customer states
typedef enum {
    WAITING_TO_ENTER,
    ENTERED,
    SITTING,
    GETTING_CAKE,
    PAYING,
    LEAVING
} CustomerState;

// Customer structure
typedef struct {
    int id;
    int arrival_time;
    pthread_t thread;
    CustomerState state;
    int chef_id;  // Which chef is serving this customer
} Customer;

// Chef structure
typedef struct {
    int id;
    pthread_t thread;
    int is_busy_baking;
    int is_busy_payment;
    int serving_customer_id;
} Chef;

// Global synchronization variables
extern pthread_mutex_t shop_mutex;
extern pthread_mutex_t sofa_mutex;
extern pthread_mutex_t payment_mutex;
extern pthread_mutex_t output_mutex;
extern pthread_mutex_t time_mutex;

extern sem_t shop_capacity;      // Limit to 25 customers
extern sem_t sofa_seats;         // Limit to 4 seats on sofa
extern sem_t ovens;              // Limit to 4 ovens
extern sem_t cash_register;      // Only 1 cash register

extern pthread_cond_t customer_ready;
extern pthread_cond_t payment_ready;
extern pthread_cond_t chef_available;

// Global state
extern int current_time;
extern int customers_in_shop;
extern int customers_on_sofa;
extern Customer *waiting_customers[MAX_CAPACITY];
extern int waiting_count;
extern Customer *sofa_queue[SOFA_CAPACITY];
extern int sofa_front, sofa_rear;

// Function prototypes
void* customer_thread(void* arg);
void* chef_thread(void* arg);

void customer_enter(Customer *c);
void customer_sit_on_sofa(Customer *c);
void customer_get_cake(Customer *c);
void customer_pay(Customer *c);
void customer_leave(Customer *c);

void chef_bake_cake(Chef *chef, Customer *c);
void chef_accept_payment(Chef *chef, Customer *c);

void print_action(int timestamp, const char *actor_type, int actor_id, const char *action, int customer_id);
void advance_time(int target_time);
int get_current_time();

void init_synchronization();
void cleanup_synchronization();

#endif // BAKERY_H
