#include "scheduler.h"
#include "config.h"
#include "tcb.h"

// array of lists of nodes organized by priority to track ready tasks
// default constructor invoked which creates the sentinel nodes
node_t scheduler_t::ready_tasks[MAX_PRIORITY + 1] = {};
std::bitset<MAX_PRIORITY + 1> scheduler_t::ready_tasks_bitmap = {};
// list of nodes for blocking tasks (not running; waiting on external condition)
// default constructor invoked to create sentinel node
node_t scheduler_t::blocking_tasks = {};
// list of nodes for suspended tasks (not able to run until out of suspended state)
// default constructor invoked to create sentinel node
node_t scheduler_t::suspended_tasks = {};
// list of nodes for boosted tasks 
// default constructor invoked to create sentinel node
node_t scheduler_t::boosted_tasks = {};
tcb_t* scheduler_t::running_task = nullptr;
tcb_t* scheduler_t::next_task_to_run = nullptr;
tcb_t* scheduler_t::idle_task_handle = nullptr;
uint64_t scheduler_t::current_tick = 0;
node_t dummy_nodes[MAX_PRIORITY + 1];
bool scheduler_t::scheduler_started = false;

extern "C" void SysTick_Handler();
extern "C" uint32_t SysTick_Config(uint32_t ticks);

template<uint8_t max>
int get_highest_set_bit(const std::bitset<max + 1>& bitset) {
    for (int i = max; i >= 0; i--) {
        if (bitset.test(i)) {
            return i;
        }
    }
    return 0;
}

void idle_task(void* params) {
    while(1) {
        // walk through the list of runnable tasks and determine if the task has been starved too long
        // if so add it to boosted lists which gets highest priority from the scheduler
        // each boosted task would have a fixed timeslice and after execution would be immediately removed from the boosted list
        for (int i = MIN_PRIORITY; i <= MAX_PRIORITY; i++) {
            tcb_t* task = scheduler_t::ready_tasks[i].get_owner();
            if (scheduler_t::get_current_tick() - task->last_tick_scheduled >= task->starvation_period) {
                task->unlink_state_node(); 
                task->link_state_node(scheduler_t::boosted_tasks.get_prev()); 
            }
        }
    }
}

bool scheduler_t::scheduler_start() {
    if (!scheduler_t::scheduler_started) {
        uint32_t return_code = SysTick_Config(MAIN_CLOCK_FREQ / 1000);
        if (return_code != 0) {
            // update errno
            return false;
        }
        scheduler_t::idle_task_handle = tcb_t::create_task(
            &idle_task, nullptr, IDLE_TASK_PRIORITY, "idle task", 128
        );
        static node_t state_node = node_t();
        scheduler_t::ready_tasks[IDLE_TASK_PRIORITY] = state_node;
        scheduler_t::ready_tasks_bitmap.set(IDLE_TASK_PRIORITY);
        scheduler_t::running_task = scheduler_t::idle_task_handle;
        scheduler_t::scheduler_started = true;
	    return true;
    }
    return false;
}

void scheduler_t::select_next_task() {
    running_task = next_task_to_run;
    running_task->last_tick_scheduled = current_tick;
    if (tcb_t::task_count == 1) {
        next_task_to_run = running_task;
    } else {
        int index = get_highest_set_bit<MAX_PRIORITY>(ready_tasks_bitmap);
        // schedule the first lower priority task if its been starved for too long
        // each ready_tasks[index] should hold state about whether a task in that priority level has been waiting for an excessive period of time
        // then the scheduler chooses it in O(1)
        // this state variable would be updated asynchronously by another module
        // if there's a higher priority task then schedule it
        if (index > next_task_to_run->priority) {
            next_task_to_run = ready_tasks[index].get_next()->get_owner();
        }
         // if no higher priority task is ready then schedule the next distinct task of equal priority
        else if (index == next_task_to_run->priority) {
            if (next_task_to_run->state_node.get_owner() != next_task_to_run) {
                next_task_to_run = next_task_to_run->state_node.get_owner();
            }
        }
        // if no tasks of equal priority then schedule the next task of priority = priority - 1
    }

    int index = get_highest_set_bit<MAX_PRIORITY>(ready_tasks_bitmap);
    if (index == next_task_to_run->priority) {
        next_task_to_run = next_task_to_run->state_node.get_next()->get_owner();
    } else {
        next_task_to_run = ready_tasks[index].get_next()->get_owner();
    }
}

uint64_t scheduler_t::get_current_tick() {
    return current_tick;
}

void SysTick_Handler(void)  { /* SysTick interrupt Handler. */
    scheduler_t::current_tick++;
}
