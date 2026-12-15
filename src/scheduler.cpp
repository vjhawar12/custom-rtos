#include "scheduler.h"
#include "config.h"
#include "tcb.h"
#include "cpu_port.h"

#define PENDSV_IRQ_N 14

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
extern "C" void PendSV_Handler();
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
        for (int i = MIN_PRIORITY; i <= MAX_PRIORITY; i++) { node_t* node = 
            scheduler_t::ready_tasks[i].get_next(); node_t* next_node = node->get_next(); tcb_t* 
            task = node->get_owner();
            // task might be nullptr if the sentinel's next node is itself
            while (task != nullptr) {
                if (scheduler_t::get_current_tick() - task->last_tick_scheduled >= task->starvation_period) {
                    task->unlink_state_node();
                    task->link_state_node(scheduler_t::boosted_tasks.get_prev());
                    // if the task moved to boosted list was the only one in the priority bucket
                    // then the bitmap needs to be updated since that bucket no longer has any ready tasks
                    if (scheduler_t::ready_tasks[i].is_empty()) {
                        scheduler_t::ready_tasks_bitmap.reset(i);
                    }
                }
                // advance node
                node = next_node;
                task = node->get_owner();
                next_node = next_node->get_next();
            }
        }
    }
}

bool scheduler_t::scheduler_start() {
    if (!scheduler_t::scheduler_started) {
        scheduler_t::idle_task_handle = tcb_t::create_task(
            &idle_task, nullptr, IDLE_TASK_PRIORITY, "idle task", 128
        );
        scheduler_t::ready_tasks_bitmap.set(IDLE_TASK_PRIORITY);
        // schedule the idle task as the first task
        scheduler_t::running_task = scheduler_t::idle_task_handle;
        uint32_t return_code = SysTick_Config(MAIN_CLOCK_FREQ / 1000);
        if (return_code != 0) {
            // update errno
            return false;
        }
        // set PendSV interrupt priority to the lowest priority so it never preempts hardware interrupts
        NVIC_SetPriority(PENDSV_IRQ_N, 0xFF);
        // set the initial value of hte process stack pointer to the idle task's SP
        set_psp(scheduler_t::running_task->stack.get_sp());
        scheduler_t::scheduler_started = true;
        // launch the idle task
        running_task->task(running_task->params);
	    return true;
    }
    return false;
}

/* scheduling priority order:
    1. boosted tasks
    2. tasks from high priority to low priority
    3. idle task

    boosted and idle task get a fixed short timeslice and they must be scheduled regularly
    other tasks get scheduled based on priority and run until they're interrupted
*/
void scheduler_t::select_next_task() {
    running_task = next_task_to_run;
    running_task->last_tick_scheduled = current_tick;
    if (tcb_t::task_count == 1) {
        next_task_to_run = running_task;
    } else {
        // check for any boosted tasks
        node_t* boosted_tasks_start = boosted_tasks.get_next();
        if (!boosted_tasks.is_empty()) {
            next_task_to_run = boosted_tasks_start->get_owner();
            // remove task from boosted task list and put it back into ready
            tcb_t* task = boosted_tasks_start->get_owner();
            task->unlink_state_node();
            task->link_state_node(ready_tasks[task->priority].get_prev());
            ready_tasks_bitmap.set(task->priority);
        } else {
            // no boosted tasks; scheduled based on priority now
            int index = get_highest_set_bit<MAX_PRIORITY>(ready_tasks_bitmap);
            // if highest priority task is of current priority then just schedule the next task in the same bucket
            if (index == next_task_to_run->priority) {
                if (next_task_to_run->state_node.get_owner() != next_task_to_run) {
                    next_task_to_run = next_task_to_run->state_node.get_owner();
                }
            }
            // schedule the task of highest priority
            else {
                next_task_to_run = ready_tasks[index].get_next()->get_owner();
            }
        }
    }
}

uint64_t scheduler_t::get_current_tick() {
    return current_tick;
}

void SysTick_Handler(void)  { /* SysTick interrupt Handler. */
    scheduler_t::current_tick++;
    if (scheduler_t::next_task_to_run != scheduler_t::running_task) {
        // triggering a pendsv interrupt
        SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
    }
}

// Saves the current values of R4-R11 in r
static inline __attribute__((always_inline)) void save_regs(cpu_regs_t* r) {
    __asm__ volatile ("STMIA %0, {R4-R11}" : : "r" (r) : "memory");
}

// Loads the previously saved register values of R4-R11 from r
static inline __attribute__((always_inline)) void load_regs(cpu_regs_t* r) {
    __asm__ volatile ("LDMIA %0, {R4-R11}" : : "r" (r) : "memory");
}

__attribute__((naked)) void PendSV_Handler(void) {
    // saving cpu execution state onto outgoing task's stack
    save_regs(&scheduler_t::running_task->regs);
    // psp needs to be manually saved
    scheduler_t::running_task->stack.set_sp((uint32_t*)get_psp());
    // selecting the next task
    scheduler_t::select_next_task();
    // loading the new task's register values into the cpu
    // psp needs to be manually retrieved
    set_psp(scheduler_t::running_task->stack.get_sp());
    load_regs(&scheduler_t::running_task->regs);
}

