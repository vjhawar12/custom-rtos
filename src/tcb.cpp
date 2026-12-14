#include "tcb.h"
#include "scheduler.h"
#include "node.h"

int tcb_t::task_count = 0;
uint32_t stack_pool_t::total_bytes_used = 0;
uint8_t stack_pool_t::stack_buffer[STACK_POOL_SIZE] = {};
uint8_t arena_pool_t::arena_pool[sizeof(tcb_t) * MAX_TASKS] = {};
uint32_t arena_pool_t::arena_offset = 0;
node_t dummy_nodes[MAX_PRIORITY + 1];

tcb_t::tcb_t(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) : 
task{_task}, params{_params}, task_name{_task_name}, state_node{this}, stack{_size} {
    if (task_count >= MAX_TASKS) {
        return;
    }
    if (!stack.allocated_successfully()) {
        return;
    }
    if (_priority > MAX_PRIORITY) {
        _priority = MAX_PRIORITY;
    }
    priority = _priority;
    scheduler_t::ready_tasks_bitmap.set(priority);
    state = READY;
}

node_t* tcb_t::unlink_state_node() {
    return state_node.unlink();
}

node_t* tcb_t::link_state_node(node_t* insert_after) {
    return state_node.link(insert_after);
}

// have the scheduler create the first dummy task to initialize the ready_tasks_start pointer
tcb_t* tcb_t::create_task(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) {
    tcb_t* new_task = arena_pool_t::allocate(_task, _params, _priority, _task_name, _size);
    if (new_task != nullptr) {
        task_count++;
    }
    if (task_count > 1) {
        node_t* new_task_node = new_task->link_state_node(scheduler_t::ready_tasks[_priority]->get_prev());
        return new_task_node->get_owner();
    }
    return new_task;
}

task_handle_t* tcb_t::rtos_task_create(task_t _task, void* _params, uint8_t _priority, const char* _task_name,  uint32_t _size) {
    if (_task == nullptr || _priority == IDLE_TASK_PRIORITY) {
        return nullptr;
    }
    return reinterpret_cast<task_handle_t*>(
        tcb_t::create_task(
            _task, _params, _priority, _task_name, _size
        )
    );
}
