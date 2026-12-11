#include "scheduler.h"

tcb_t* scheduler_t::ready_tasks[MAX_PRIORITY + 1] = {};
std::bitset<MAX_PRIORITY + 1> scheduler_t::ready_tasks_bitmap = {};
tcb_t* scheduler_t::blocking_tasks_start = nullptr;
tcb_t* scheduler_t::suspended_tasks_start = nullptr;
tcb_t* scheduler_t::running_task = nullptr;
tcb_t* scheduler_t::next_task_to_run = nullptr;
uint64_t scheduler_t::current_tick = 0;
bool scheduler_t::scheduler_started = false;

bool scheduler_t::scheduler_start() {
    if (!scheduler_t::scheduler_started) {
        scheduler_t::scheduler_started = true;
        return true;
    }
    return false;
}