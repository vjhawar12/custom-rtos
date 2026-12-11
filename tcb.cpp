#include "tcb.h"
#include "scheduler.h"

int tcb_t::task_count = 0;
uint8_t tcb_t::stack_pool[STACK_POOL_SIZE] = {}; 
uint32_t tcb_t::stack_pool_start = 0;
constexpr uint32_t tcb_t::stack_pool_end = STACK_POOL_SIZE; 
alignas(tcb_t) static uint8_t tcb_arena[MAX_TASKS * sizeof(tcb_t)] = {}; 
uint32_t tcb_t::tcb_arena_start = 0;
const uint32_t tcb_t::tcb_arena_end = MAX_TASKS * sizeof(tcb_t); 

tcb_t::tcb_t(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) : 
task{_task}, params{_params}, task_name{_task_name}, size{_size} {
    if (task_count >= MAX_TASKS || stack_pool + size > stack_end) {
        return;
    } else if (task_count == 0) {
        this->state_node_next = this;
        this->state_node_prev = this;
        scheduler_t::ready_tasks[0] = this;
        task_count++;
    } else {
        task_count++;
        priority = _priority > MAX_PRIORITY? MAX_PRIORITY : _priority > IDLE_TASK_PRIORITY? _priority : MIN_PRIORITY; 
        stack_start = &stack_pool[stack_pool_start]; 
        stack_end = &stack_pool[stack_pool_start + size];
        stack_pool_start += size;
        scheduler_t::ready_tasks_bitmap.set(_priority);
        state = READY;
    }
}

task_handle_t* tcb_t::unlink() {
    this->state_node_prev->state_node_next = this->state_node_next; 
    this->state_node_next->state_node_prev = this->state_node_prev;
    this->state_node_next = nullptr;
    this->state_node_prev = nullptr;
    return reinterpret_cast<task_handle_t*>(this);
}

task_handle_t* tcb_t::link(tcb_t* insert_after) {
    tcb_t* next = insert_after->state_node_next; 
    insert_after->state_node_next = this;
    this->state_node_next = next; 
    this->state_node_prev = insert_after;
    next->state_node_prev = this;
    return reinterpret_cast<task_handle_t*>(this); 
}

// have the scheduler create the first dummy task to initialize the ready_tasks_start pointer
task_handle_t* tcb_t::create_task(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) {
    tcb_t* new_task = new (tcb_arena + tcb_arena_start) tcb_t(_task, _params, _priority, _task_name, _size); 
    tcb_arena_start += sizeof(tcb_t);
    if (task_count > 1) {
        return new_task->link(scheduler_t::ready_tasks[_priority]->state_node_prev);  
    }
    return reinterpret_cast<task_handle_t*>(new_task);
}