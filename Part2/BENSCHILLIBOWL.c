#include "BENSCHILLIBOWL.h"

#include <assert.h>
#include <stdlib.h>
#include <time.h>

bool IsEmpty(BENSCHILLIBOWL* bcb);
bool IsFull(BENSCHILLIBOWL* bcb);
void AddOrderToBack(Order **orders, Order *order);

MenuItem BENSCHILLIBOWLMenu[] = { 
    "BensChilli", 
    "BensHalfSmoke", 
    "BensHotDog", 
    "BensChilliCheeseFries", 
    "BensShake",
    "BensHotCakes",
    "BensCake",
    "BensHamburger",
    "BensVeggieBurger",
    "BensOnionRings",
};
int BENSCHILLIBOWLMenuLength = 10;

/* The menu is immutable. Serialize access to the random generator. */
MenuItem PickRandomMenuItem(void) {
    static pthread_mutex_t menu_lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&menu_lock);
    int index = rand() % BENSCHILLIBOWLMenuLength;
    pthread_mutex_unlock(&menu_lock);
    return BENSCHILLIBOWLMenu[index];
}

BENSCHILLIBOWL* OpenRestaurant(int max_size, int expected_num_orders) {
    if (max_size <= 0 || expected_num_orders < 0) return NULL;
    BENSCHILLIBOWL *bcb = calloc(1, sizeof *bcb);
    if (!bcb) return NULL;

    bcb->max_size = max_size;
    bcb->expected_num_orders = expected_num_orders;
    bcb->next_order_number = 1;
    if (pthread_mutex_init(&bcb->mutex, NULL)) goto free_restaurant;
    if (pthread_cond_init(&bcb->can_add_orders, NULL)) goto destroy_mutex;
    if (pthread_cond_init(&bcb->can_get_orders, NULL)) goto destroy_add;
    puts("Restaurant is open!");
    return bcb;

destroy_add:
    pthread_cond_destroy(&bcb->can_add_orders);
destroy_mutex:
    pthread_mutex_destroy(&bcb->mutex);
free_restaurant:
    free(bcb);
    return NULL;
}

void CloseRestaurant(BENSCHILLIBOWL* bcb) {
    /* All threads have joined, so no one can change the counts. */
    assert(IsEmpty(bcb) && bcb->orders == NULL);
    assert(bcb->orders_handled == bcb->expected_num_orders);
    assert(bcb->next_order_number - 1 == bcb->orders_handled);
    pthread_cond_destroy(&bcb->can_get_orders);
    pthread_cond_destroy(&bcb->can_add_orders);
    pthread_mutex_destroy(&bcb->mutex);
    free(bcb);
    puts("Restaurant is closed!");
}

bool IsEmpty(BENSCHILLIBOWL* bcb) {
    return bcb->current_size == 0;
}

bool IsFull(BENSCHILLIBOWL* bcb) {
    return bcb->current_size == bcb->max_size;
}

void AddOrderToBack(Order **orders, Order *order) {
    while (*orders) orders = &(*orders)->next;
    order->next = NULL;
    *orders = order;
}

int AddOrder(BENSCHILLIBOWL* bcb, Order* order) {
    pthread_mutex_lock(&bcb->mutex);
    while (IsFull(bcb))
        pthread_cond_wait(&bcb->can_add_orders, &bcb->mutex);

    int number = bcb->next_order_number++;
    order->order_number = number;
    AddOrderToBack(&bcb->orders, order);
    bcb->current_size++;
    pthread_cond_signal(&bcb->can_get_orders);
    pthread_mutex_unlock(&bcb->mutex);
    return number;
}

Order *GetOrder(BENSCHILLIBOWL* bcb) {
    pthread_mutex_lock(&bcb->mutex);
    while (IsEmpty(bcb) && bcb->orders_handled < bcb->expected_num_orders)
        pthread_cond_wait(&bcb->can_get_orders, &bcb->mutex);

    Order *order = bcb->orders;
    if (order) {
        bcb->orders = order->next;
        order->next = NULL;
        bcb->current_size--;
        bcb->orders_handled++;
        pthread_cond_signal(&bcb->can_add_orders);
        /* Wake every waiting cook when no future order can arrive. */
        if (bcb->orders_handled == bcb->expected_num_orders)
            pthread_cond_broadcast(&bcb->can_get_orders);
    }
    pthread_mutex_unlock(&bcb->mutex);
    return order;
}
