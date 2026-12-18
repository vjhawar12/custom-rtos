#include "synchronization.h"

// attempt to acquire mutex; block up to timeout_ticks
bool rtos_mutex_t::try_acquire_for(uint32_t timeout_ticks) {
    if (in_thread_mode()) {return false;}
    // set mutex_deadline if not set
    if (!scheduler_t::running_task->active_mutex) {
        scheduler_t::running_task->active_mutex = true;
        scheduler_t::running_task->mutex_deadline = scheduler_t::get_current_tick() + timeout_ticks;
    }
    // if timeout_ticks elapsed return false immediately
    if (scheduler_t::get_current_tick() >= scheduler_t::running_task->mutex_deadline) {
        scheduler_t::running_task->active_mutex = false;
        return false;
    }
    // if unlocked return true immediately
    if (!locked) {
        scheduler_t::running_task->active_mutex = false;
        locked = true;
        owner = scheduler_t::running_task;
        return true;
    }
    // if locked insert running_task into wait_list and block for timeout_ticks
    scheduler_t::running_task->link_wait_node_before(wait_list.get_prev());
    scheduler_t::running_task->link_state_node_before(scheduler_t::blocking_tasks.get_prev());
    return false;
}

// non-blocking attempt to acquire mutex; returns immediately
bool rtos_mutex_t::try_acquire() {
    if (in_thread_mode()) {return false;}
    // if unlocked return true immediately
    if (!locked) {
        scheduler_t::running_task->active_mutex = false;
        locked = true;
        owner = scheduler_t::running_task;
        return true;
    }
    // can't lock because mutex is already locked or invalid task handle passed
    return false;
}

// block until acquired
bool rtos_mutex_t::acquire() {
    if (in_thread_mode()) {return false;}
    // this executes before task is blocked or after the scheduler unblocks the task by evaluating condition
    if (!locked) {
        scheduler_t::running_task->active_mutex = false;
        locked = true;
        owner = scheduler_t::running_task;
        return true;
    }
    // set the blocking condition
    scheduler_t::running_task->condition = condition_t(wait, this);
    // block indefinately
    rtos_task_t::_block(&scheduler_t::blocking_condition_tasks, BLOCKING);
    return false;
}

// give up the mutex immediately
void rtos_mutex_t::release() {
    if (in_thread_mode()) {return;}
    owner = nullptr;
    locked = false;
    wait_list.get_owner()->unlink_state_node();
    wait_list.get_owner()->link_state_node_before(scheduler_t::ready_tasks[wait_list.get_owner()->priority].get_prev());
    wait_list.get_owner()->unlink_wait_node();
}

bool rtos_mutex_t::is_locked() {
    return locked;
}

bool rtos_mutex_t::in_thread_mode() {
    return get_IPSR() == 0x0;
}
