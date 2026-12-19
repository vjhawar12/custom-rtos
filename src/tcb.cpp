#include "tcb.h"
#include "scheduler.h"
#include "node.h"

int tcb_t::task_count = 0;
uint32_t stack_pool_t::total_bytes_used = 0;
alignas(8) uint8_t stack_pool_t::stack_buffer[STACK_POOL_SIZE] = {};

class arena_pool_t {
protected:
    alignas(8) static uint8_t arena_pool[sizeof(tcb_t) * MAX_TASKS];
    static uint32_t arena_offset;
public:
    static tcb_t* allocate(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t size) {
        tcb_t* new_task = new (arena_pool_t::arena_pool + arena_pool_t::arena_offset) tcb_t(_task, _params, _priority, _task_name, size);
        if (!new_task->stack.allocated_successfully()) {return nullptr;}
        arena_offset += sizeof(tcb_t);
        return new_task;
    }
};

alignas(8) uint8_t arena_pool_t::arena_pool[sizeof(tcb_t) * MAX_TASKS] = {};
uint32_t arena_pool_t::arena_offset = 0;

tcb_t::tcb_t(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) :
state_node{this}, task{_task}, params{_params}, priority{_priority}, task_name{_task_name}, stack{_size}
{
    if (stack.allocated_successfully()) {
        scheduler_t::ready_tasks_bitmap.set(priority);
        state = READY;
    }
}

node_t<tcb_t>* tcb_t::unlink_state_node() {
    return state_node.unlink();
}

node_t<tcb_t>* tcb_t::link_state_node_after(node_t<tcb_t>* target) {
    return state_node.link(target);
}

node_t<tcb_t>* tcb_t::link_state_node_before(node_t<tcb_t>* target) {
    return state_node.link(target->get_prev());
}

node_t<tcb_t>* tcb_t::unlink_wait_node() {
    return wait_node.unlink();
}

node_t<tcb_t>* tcb_t::link_wait_node_after(node_t<tcb_t>* target) {
    return wait_node.link(target);
}

node_t<tcb_t>* tcb_t::link_wait_node_before(node_t<tcb_t>* target) {
    return wait_node.link(target->get_prev());
}

// have the scheduler create the first dummy task to initialize the ready_tasks_start pointer
tcb_t* tcb_t::create_task(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) {
    if (_task == nullptr || task_count >= MAX_TASKS || _priority > MAX_PRIORITY) {
        return nullptr;
    }
    tcb_t* new_task = arena_pool_t::allocate(_task, _params, _priority, _task_name, _size);
    if (new_task == nullptr) return nullptr;
    task_count++;
    node_t<tcb_t>* new_task_node = new_task->link_state_node_before(&(scheduler_t::ready_tasks[_priority]));
    return new_task_node->get_owner();
}

task_handle_t* tcb_t::rtos_task_create(task_t _task, void* _params, uint8_t _priority, const char* _task_name,  uint32_t _size) {
    if (_priority == IDLE_TASK_PRIORITY) return nullptr;
    return reinterpret_cast<task_handle_t*>(
        tcb_t::create_task(
            _task, _params, _priority, _task_name, _size
        )
    );
}

// call this to inspect the register value for a task anytime it is currently not running (like from another task or a exception handler)
const cpu_regs_t* task_stack_t::debug_frame() const {
    return reinterpret_cast<const cpu_regs_t*>(sp);
}
