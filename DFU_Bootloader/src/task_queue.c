#include <stdint.h>
#include <stdbool.h>

#define MAX_TASKS 8

typedef void (*task_fn_t)(void *context);

typedef struct {
    task_fn_t fn;
    void *context;
} task_item_t;

static volatile task_item_t task_queue[MAX_TASKS];
static volatile uint8_t head = 0;
static volatile uint8_t tail = 0;

// Called from ISR or any context
bool task_q_dispatch_task(task_fn_t fn, void *context) {
    uint8_t next = (head + 1) % MAX_TASKS;
    if (next == tail) {
        // Queue full
        return false;
    }

    task_queue[head].fn = fn;
    task_queue[head].context = context;
    head = next;

    return true;
}

// Called from main loop
void task_q_dispatch_loop(void) {
    while (tail != head) {
        task_item_t task = task_queue[tail];
        tail = (tail + 1) % MAX_TASKS;
        if(task.fn){
            task.fn(task.context);
        }

    }
}
