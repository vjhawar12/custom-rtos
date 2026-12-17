#include "scheduler.h"
#include "tcb.h"

class rtos_task_t final : private scheduler_t {
private:
    static void _block(node_t* blocking_tasks_head, exec_state_t state);
public:
    static void rtos_task_delay(uint32_t);
    static void rtos_task_delay_until(condition_t cond);
    static void rtos_task_suspend();
    static void rtos_task_resume(task_handle_t*);
    static void rtos_task_block(condition_t condition);

    friend rtos_mutex_t;
};