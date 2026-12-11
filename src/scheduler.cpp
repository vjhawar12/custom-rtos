#include "scheduler.h"
#include "tcb.h"

node_t* scheduler_t::ready_tasks[MAX_PRIORITY + 1] = {};
std::bitset<MAX_PRIORITY + 1> scheduler_t::ready_tasks_bitmap = {};
tcb_t* scheduler_t::blocking_tasks_start = nullptr;
tcb_t* scheduler_t::suspended_tasks_start = nullptr;
tcb_t* scheduler_t::running_task = nullptr;
tcb_t* scheduler_t::next_task_to_run = nullptr;
uint64_t scheduler_t::current_tick = 0;
bool scheduler_t::scheduler_started = false;

extern "C" void SysTick_Handler();
extern "C" uint32_t SysTick_Config(uint32_t ticks);

void idle_task(void* params) {
    (void*)params;
	while(1) {

	}
}

int get_highest_set_bit(const std::bitset<MAX_PRIORITY + 1>& bitset) {
    for (int i = MAX_PRIORITY; i >= 0; i--) {
        if (bitset.test(i)) {
            return i;
        }
    }
    return 0;
}

bool scheduler_t::scheduler_start() {
    if (!scheduler_t::scheduler_started) {
        uint32_t return_code = SysTick_Config(MAIN_CLOCK_FREQ / 1000);
        if (return_code != 0) {
            // update errno
            return false;
        }
        scheduler_t::scheduler_started = true;
        scheduler_t::idle_task_handle = tcb_t::create_task(
		    &idle_task, nullptr, IDLE_TASK_PRIORITY, "idle task", 32
	    );
	    return true;
    }
    return false;
}

void scheduler_t::select_next_task() {
    running_task = next_task_to_run;
    int index = get_highest_set_bit(ready_tasks_bitmap);
    if (index == next_task_to_run->priority && !next_task_to_run->state_node.circular()) {
        next_task_to_run = next_task_to_run->state_node.get_next()->get_owner();
    } else {
        next_task_to_run = ready_tasks[index]->get_owner();
    }
}

void SysTick_Handler(void)  { /* SysTick interrupt Handler. */
    scheduler_t::current_tick++;
}
