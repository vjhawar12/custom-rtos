#include "tcb.h"
#include "scheduler.h"
#include "node.h"

int tcb_t::task_count = 0;
uint8_t tcb_t::stack_pool[STACK_POOL_SIZE] = {}; 
uint32_t tcb_t::stack_pool_start = 0;
const uint32_t tcb_t::stack_pool_end = STACK_POOL_SIZE; 
alignas(tcb_t) static uint8_t tcb_arena[MAX_TASKS * sizeof(tcb_t)] = {}; 
uint32_t tcb_t::tcb_arena_start = 0;
const uint32_t tcb_t::tcb_arena_end = MAX_TASKS * sizeof(tcb_t); 
node_t dummy_nodes[MAX_PRIORITY + 1];

void idle_task(void* params) {
    while(1) {}
}

tcb_t::tcb_t(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) : 
task{_task}, params{_params}, task_name{_task_name}, size{_size} {
    if (task_count >= MAX_TASKS || stack_pool + size > stack_end) {
        return;
    } else {
        priority = _priority > MAX_PRIORITY? MAX_PRIORITY : _priority > IDLE_TASK_PRIORITY? _priority : MIN_PRIORITY; 
        stack_start = &stack_pool[stack_pool_start];
        stack_end = &stack_pool[stack_pool_start + size];
        stack_pool_start += size;
        scheduler_t::ready_tasks_bitmap.set(priority);
        state = READY;
        task_count++;
    }
}

node_t* tcb_t::unlink_state_node() {
    return state_node.unlink();
}

node_t* tcb_t::link_state_node(node_t* insert_after) {
    return state_node.link(insert_after);
}

// have the scheduler create the first dummy task to initialize the ready_tasks_start pointer
tcb_t* tcb_t::create_task(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) {
    if (task_count == 0) {
        static node_t state_node = node_t();
        scheduler_t::ready_tasks[IDLE_TASK_PRIORITY] = &state_node;
        scheduler_t::ready_tasks_bitmap.set(IDLE_TASK_PRIORITY);
        for (int i = MIN_PRIORITY; i <= MAX_PRIORITY; i++) {
            scheduler_t::ready_tasks[i] = &dummy_nodes[i];
        }
        scheduler_t::running_task = scheduler_t::idle_task_handle;
        task_count++;
        scheduler_t::idle_task_handle = tcb_t::create_task(
            &idle_task, nullptr, IDLE_TASK_PRIORITY, "idle task", 32
        );
    }

    tcb_t* new_task = new (tcb_arena + tcb_arena_start) tcb_t(_task, _params, _priority, _task_name, _size); 
    tcb_arena_start += sizeof(tcb_t);
    if (task_count > 1) {
        node_t* new_task_node = new_task->link_state_node(scheduler_t::ready_tasks[_priority]->get_prev());
        return new_task_node->get_owner();
    }
    return new_task;
}

task_handle_t* tcb_t::rtos_task_create(task_t _task, void* _params, uint8_t _priority, const char* _task_name,  uint32_t _size) {
    return reinterpret_cast<task_handle_t*>(
        tcb_t::create_task(
            _task, _params, _priority, _task_name, _size
        )
    );
}
