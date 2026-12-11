#ifndef TCB_H
#define TCB_H

#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "node.h"


class tcb_t; 

typedef void(*task_t)(void*);

enum exec_state_t {
    RUNNING,
    READY,
    BLOCKING,   
    SUSPENDED,
};

// opaque handle to avoid returning a tcb_t* directly so caller can't modify internal state 
// this is a forward declaration that is explicitly never defined so the caller can never access any internal fields because none are defined
class task_handle_t;
class node_t;

class tcb_t {
private:
    // forbidding heap allocation of tcb_t structure both inside the RTOS kernel and externally by users
    static void* operator new(size_t) = delete;
    static void* operator new[](size_t) = delete;
    // explicitly defining placement new so it can be used from inside the RTOS kernel but not externally (as its private)
    static void* operator new(size_t, void* ptr) noexcept {return ptr;}
    static void operator delete(void*, void*) noexcept {}

    tcb_t(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size);

    // have the scheduler create the first dummy task to initialize the ready_tasks_start pointer
    static tcb_t* create_task(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size);

    static int task_count;
    static uint8_t stack_pool[STACK_POOL_SIZE];
    static uint32_t stack_pool_start;
    const static uint32_t stack_pool_end;
    static uint32_t tcb_arena_start;
    const static uint32_t tcb_arena_end;
    // intrusive pointer instance  to track the state in a doubly linked list without using STL List
    node_t state_node;

public:
    task_t task = nullptr;
    void* params = nullptr;
    uint8_t priority = 0;
    exec_state_t state = SUSPENDED;
    const char* task_name = "task"; 
    uint32_t size;
    uint8_t *stack_start = &stack_pool[stack_pool_start];  
    uint8_t *stack_end = stack_start;
    // stack pointer to track the top of the stack 
    uint8_t* sp = nullptr;
    // wake up time for thread if its sleeping
    uint64_t wake_up_tick = 0;
    // helper to remove tasks from lists like ready_tasks, blocking_tasks, and suspended_tasks
    node_t* unlink_state_node();
    // helper to add tasks from lists like ready_tasks, blocking_tasks, and suspended_tasks
    node_t* link_state_node(node_t* insert_after);

    static task_handle_t* rtos_task_create(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size); 

    friend class scheduler_t;
};

#endif
