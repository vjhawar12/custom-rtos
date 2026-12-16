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
    (void)params;
    while(1) {
        // walk through the list of runnable tasks and determine if the task has been starved too long
        // if so add it to boosted lists which gets highest priority from the scheduler
        // each boosted task would have a fixed timeslice and after execution would be immediately removed from the boosted list
        for (int i = MIN_PRIORITY; i <= MAX_PRIORITY; i++) {
            node_t* node = scheduler_t::ready_tasks[i].get_next();
            node_t* next_node = node->get_next();
            tcb_t* task = node->get_owner();
            // task might be nullptr if the sentinel's next node is itself
            while (task != nullptr) {
                if (scheduler_t::get_current_tick() - task->last_tick_scheduled >= task->starvation_period) {
                    task->unlink_state_node();
                    task->link_state_node_before(&scheduler_t::boosted_tasks);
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
        set_pendsv_lowest_prio();
        // set the initial value of the process stack pointer to the idle task's SP
        set_psp(scheduler_t::running_task->stack.get_sp());
        scheduler_t::scheduler_started = true;
        // launch the idle task
        running_task->task(running_task->params);
	    return true;
    }
    return false;
}

/*
scheduling priority order:
    1. boosted tasks
    2. tasks from high priority to low priority
    3. idle task

boosted and idle task get a fixed short timeslice and they must be scheduled regularly
other tasks get scheduled based on priority and run until they're interrupted
*/
void scheduler_t::select_next_task() {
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
            task->link_state_node_before(&(ready_tasks[task->priority]));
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

void rtos_task_t::rtos_task_delay(uint32_t ticks) {
    uint64_t new_wake_up_tick = scheduler_t::get_current_tick() + ticks;
    node_t* blocking_tasks_head = &scheduler_t::blocking_tasks;
    while (blocking_tasks_head != scheduler_t::blocking_tasks.get_prev()) {
        if (blocking_tasks_head->get_owner()->wake_up_tick >= new_wake_up_tick) {
            break;
        }
        blocking_tasks_head = blocking_tasks.get_next();
    }
    scheduler_t::running_task->state = BLOCKING;
    scheduler_t::running_task->wake_up_tick = new_wake_up_tick;
    scheduler_t::running_task->unlink_state_node();
    scheduler_t::running_task->link_state_node_before(blocking_tasks_head);
    if (scheduler_t::ready_tasks[scheduler_t::running_task->priority].is_empty()) {
        scheduler_t::ready_tasks_bitmap.reset(scheduler_t::running_task->priority);
    }
    rtos_task_t::rtos_task_yield();
}

void rtos_task_t::rtos_task_suspend() {
    node_t* suspended_tasks_head = &scheduler_t::suspended_tasks;
    scheduler_t::running_task->state = SUSPENDED;
    scheduler_t::running_task->unlink_state_node();
    scheduler_t::running_task->link_state_node_before(suspended_tasks_head);
    if (scheduler_t::ready_tasks[scheduler_t::running_task->priority].is_empty()) {
        scheduler_t::ready_tasks_bitmap.reset(scheduler_t::running_task->priority);
    }
    rtos_task_t::rtos_task_yield();
}

void rtos_task_t::rtos_task_yield() {
    // choose the next task
    scheduler_t::select_next_task();
    // triggering a pendsv interrupt; automatically cleared upon entering PendSV_Handler()
    if (scheduler_t::next_task_to_run != scheduler_t::running_task) {
        SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
    }
}

void rtos_task_t::_rtos_task_resume(tcb_t* task) {
    if (task == nullptr) {return;}
    task->unlink_state_node();
    task->link_state_node_before(&(scheduler_t::ready_tasks[task->priority]));
    scheduler_t::ready_tasks_bitmap.set(task->priority);
    task->state = READY;
}


void rtos_task_t::rtos_task_resume(task_handle_t* task) {
    rtos_task_t::_rtos_task_resume(reinterpret_cast<tcb_t*>(task));
}

void SysTick_Handler(void) {
    // wake up sleeping tasks if needed
    node_t* blocking_tasks_head = &scheduler_t::blocking_tasks;
    if (scheduler_t::get_current_tick() >= blocking_tasks_head->get_owner()->wake_up_tick) {
        while (blocking_tasks_head != scheduler_t::blocking_tasks.get_prev()) {
            if (blocking_tasks_head->get_owner()->wake_up_tick >= scheduler_t::get_current_tick()) {
                node_t* expired_task = blocking_tasks_head;
                expired_task->get_owner()->unlink_state_node();
                expired_task->get_owner()->link_state_node_before(&(scheduler_t::ready_tasks[expired_task->get_owner()->priority]));
                scheduler_t::ready_tasks_bitmap.set(expired_task->get_owner()->priority);
            }
            blocking_tasks_head = scheduler_t::blocking_tasks.get_next();
        }
    }
    // increment the current tick
    scheduler_t::current_tick++;
    // yield control
    rtos_task_t::rtos_task_yield();
}

// need C linkage to avoid C++ name mangling so we can branch to this function from PendSV_Handler easily
extern "C" uint32_t* pendsv_switch_context(uint32_t* psp) {
    // save the outgoing task's SP by setting current_task.stack.sp = psp
    scheduler_t::running_task->stack.set_sp(reinterpret_cast<uint8_t*>(psp));
    scheduler_t::running_task = scheduler_t::next_task_to_run;
    scheduler_t::running_task->last_tick_scheduled = scheduler_t::get_current_tick();
    // return the incoming task's SP value so we can set PSP to it
    return reinterpret_cast<uint32_t*>(scheduler_t::running_task->stack.get_sp());
}

__attribute__((naked)) void PendSV_Handler(void) {
    // save cpu execution state onto outgoing task's stack
    // update running task
    // load incoming task's stored register values into the cpu registers
    // exit out of this handler
    // before this handler runs, the special registers are automatically saved so we don't need to save them ourselves
    // this handler is executing in handler mode, so it defaults to using the MSP, but for saving register values we need to override that and store them on the process' stack which is why we use STMDB and not ordinary PUSH
    __asm__(
        "MRS R0, PSP \n" // storing the top of the outgoing task's stack value (i.e the current PSP value) into R0
        "STMDB R0!, {R4-R11} \n" // storing the general purpose registers (do not get automatically saved) after R0
        "PUSH {LR} \n" // storing the link register (containing EXC_RETURN) onto MSP so we can return out of this function after we overwrite LR with pendsv_switch_context; otherwise we lose LR and get stuck in PendSV_Handler even once its done!
        "BL pendsv_switch_context \n" // branching to the helper function (taking R0 as first arg by default), but CPU is still in handler mode because we're calling it from the handler function
        "POP {LR} \n" // restoring LR i.e. setting it back to what it was before which is EXC_RETURN; now we're able to use BX LR to get out of PendSV_Handler
        "LDMIA R0!, {R4-R11} \n" // the R4-11 register values need to be set to the values saved on the incoming task's stack
        "MSR PSP, R0 \n" // setting PSP to R0 which stores the top of the stack (from pendsv_switch_context) for the incoming task
        "BX LR \n" // finished the context switch!
    );
}

