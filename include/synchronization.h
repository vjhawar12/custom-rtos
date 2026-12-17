#ifndef SYNCHRONIZATION_H
#define SYNCHRONIZATION_H

#include <stdint.h>
#include "node.h"
#include "scheduler.h"
#include "rtos_task.h"
#include "tcb.h"

class rtos_mutex_t {
private:
    bool locked = false;
    // single owner for now
    tcb_t* owner = nullptr;
    // intrusive sentinel list of node_t objects that are waiting for the mutex
    node_t wait_list{};
    // mutex acquire condition
    static inline bool wait(void* ctx) {
        if (ctx == nullptr) {
            return true;
        }
        rtos_mutex_t* mutex = (rtos_mutex_t*)ctx;
        return mutex->locked;
    }
public:
    // attempt to acquire mutex; block up to timeout_ticks
    bool try_acquire_for(uint32_t timeout_ticks) {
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
    bool try_acquire() {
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
    bool acquire() {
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
    void release() {
        owner = nullptr;
        locked = false;
        wait_list.get_owner()->unlink_state_node();
        wait_list.get_owner()->link_state_node_before(scheduler_t::ready_tasks[wait_list.get_owner()->priority].get_prev());
        wait_list.get_owner()->unlink_wait_node();
    }

    bool is_locked() {
        return locked;
    }
};

#endif
