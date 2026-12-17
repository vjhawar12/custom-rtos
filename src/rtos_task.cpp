#include "rtos_task.h"
#include "scheduler.h"
#include "tcb.h"

void rtos_task_t::_block(node_t* blocking_tasks_head, exec_state_t state) {
    scheduler_t::running_task->state = state;
    scheduler_t::running_task->unlink_state_node();
    scheduler_t::running_task->link_state_node_before(blocking_tasks_head);
    if (scheduler_t::ready_tasks[scheduler_t::running_task->priority].is_empty()) {
        scheduler_t::ready_tasks_bitmap.reset(scheduler_t::running_task->priority);
    }
    rtos_task_t::rtos_task_yield();
}

void rtos_task_t::rtos_task_delay(uint32_t ticks) {
    uint64_t new_wake_up_tick = scheduler_t::get_current_tick() + ticks;
    node_t* blocking_tasks_head = &scheduler_t::blocking_tasks;
    while (blocking_tasks_head != scheduler_t::blocking_tasks.get_prev()) {
        if (blocking_tasks_head->get_owner()->wake_up_tick >= new_wake_up_tick) {
            break;
        }
        blocking_tasks_head = blocking_tasks.get_next();
    }
    scheduler_t::running_task->wake_up_tick = new_wake_up_tick;
    rtos_task_t::_block(blocking_tasks_head, BLOCKING);
}


void rtos_task_t::rtos_task_delay_until(condition_t condition) {
    scheduler_t::running_task->condition = condition;
    rtos_task_t::_block(&scheduler_t::blocking_condition_tasks, BLOCKING);
}

void rtos_task_t::rtos_task_suspend() {
    rtos_task_t::_block(&scheduler_t::suspended_tasks, SUSPENDED);
}

void rtos_task_t::rtos_task_resume(task_handle_t* task) {
    scheduler_t::_rtos_task_resume(reinterpret_cast<tcb_t*>(task));
}

