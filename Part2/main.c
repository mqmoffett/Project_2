#include <time.h>
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>

#include "BENSCHILLIBOWL.h"

// Feel free to play with these numbers! This is a great way to
// test your implementation.
#define BENSCHILLIBOWL_SIZE 100
#define NUM_CUSTOMERS 90
#define NUM_COOKS 10
#define ORDERS_PER_CUSTOMER 3
#define EXPECTED_NUM_ORDERS NUM_CUSTOMERS * ORDERS_PER_CUSTOMER

// Global variable for the restaurant.
BENSCHILLIBOWL *bcb;

void* BENSCHILLIBOWLCustomer(void* tid) {
    int customer_id = *(int *)tid;
    for (int i = 0; i < ORDERS_PER_CUSTOMER; i++) {
        Order *order = malloc(sizeof *order);
        if (!order) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        order->customer_id = customer_id;
        order->menu_item = PickRandomMenuItem();
        AddOrder(bcb, order);
        /* Ownership transfers to the cook when AddOrder enqueues it. */
    }
    return NULL;
}

void* BENSCHILLIBOWLCook(void* tid) {
    int cook_id = *(int *)tid;
    int orders_fulfilled = 0;
    Order *order;
    while ((order = GetOrder(bcb)) != NULL) {
        orders_fulfilled++;
        free(order);
    }
    puts("No more orders");
    printf("Cook #%d fulfilled %d orders\n", cook_id, orders_fulfilled);
    return NULL;
}

static void check_thread(int error) {
    if (error) {
        fprintf(stderr, "Thread operation failed: %s\n", strerror(error));
        exit(EXIT_FAILURE);
    }
}

int main(void) {
    pthread_t cooks[NUM_COOKS], customers[NUM_CUSTOMERS];
    int cook_ids[NUM_COOKS], customer_ids[NUM_CUSTOMERS];
    srand((unsigned)time(NULL));
    bcb = OpenRestaurant(BENSCHILLIBOWL_SIZE, EXPECTED_NUM_ORDERS);
    if (!bcb) {
        fputs("Could not open restaurant\n", stderr);
        return EXIT_FAILURE;
    }
    for (int i = 0; i < NUM_COOKS; i++) {
        cook_ids[i] = i;
        check_thread(pthread_create(&cooks[i], NULL, BENSCHILLIBOWLCook, &cook_ids[i]));
    }
    for (int i = 0; i < NUM_CUSTOMERS; i++) {
        customer_ids[i] = i;
        check_thread(pthread_create(&customers[i], NULL, BENSCHILLIBOWLCustomer, &customer_ids[i]));
    }
    for (int i = 0; i < NUM_CUSTOMERS; i++)
        check_thread(pthread_join(customers[i], NULL));
    for (int i = 0; i < NUM_COOKS; i++)
        check_thread(pthread_join(cooks[i], NULL));

    CloseRestaurant(bcb);
    return EXIT_SUCCESS;
}
