
#ifndef TASK_QUEUE_H
#define TASK_QUEUE_H

#include <stdint.h>
#include <stdbool.h>


#ifdef __cplusplus
extern "C" {
#endif

typedef void (*task_fn_t)(void *context);

bool task_q_dispatch_task(task_fn_t fn, void *context);

void task_q_dispatch_loop(void);


#ifdef __cplusplus
}
#endif

#endif // TASK_QUEUE_H
