#ifndef SYNCHRONiZATION_H
#define SYNCHRONIZATION_H

#include <stdint.h>
#include "tcb.h"

class rtos_mutex_t {
private:
    bool is_locked;
    // single owner for now
    tcb_t* owner;
    // intrusive sentinel list of node_t objects that are waiting for the mutex
    node_t* wait_list;
public:
    // attempt to acquire mutex
    // if locked insert running_task into wait_list and block for timeout_ticks
    // if unlocked return true immediately
    // if timeout_ticks elapsed return false immediately
    bool try_lock_for(uint32_t timeout_ticks) {
        if (!scheduler_t::running_task->active_mutex) {
            scheduler_t::running_task->active_mutex = true;
            scheduler_t::running_task->deadline = scheduler_t::get_current_tick() + timeout_ticks;
        }
        if (!is_locked) {
            scheduler_t::running_task->active_mutex = false;
            return true;
        }
        if (scheduler_t::get_current_tick() >= scheduler_t::running_task->deadline) {
            scheduler_t::running_task->active_mutex = false;
            return false;
        }
        
    }
};

#endif
