#ifndef TCB_H
#define TCB_H

#include <stdint.h>
#include <stddef.h>
#include <functional>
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

class stack_pool_t {
protected:
    alignas(8) static uint8_t stack_buffer[STACK_POOL_SIZE];
    static uint32_t total_bytes_used;
};

class task_stack_t : private stack_pool_t {
private:
    uint8_t* top = 0;
    uint32_t size = 0;
    uint8_t* sp = 0;
    bool allocation_successful = false;
    const int ALIGNED = 8U;

public:
    task_stack_t(uint32_t size) {
        if (STACK_POOL_SIZE - ((total_bytes_used + size + ALIGNED - 1) & ~(ALIGNED - 1)) >= size) {
            this->top = &stack_buffer[(total_bytes_used + size + ALIGNED - 1) & ~(ALIGNED - 1)];
            this->size = size;
            this->sp = top;
            total_bytes_used = (total_bytes_used + size + ALIGNED - 1) & ~(ALIGNED - 1);
            allocation_successful = true;
        } else {
            allocation_successful = false;
        }
    }

    bool allocated_successfully() {return allocation_successful;}
};

class arena_pool_t;

class tcb_t {
private:
    // forbidding heap allocation of tcb_t structure both inside the RTOS kernel and externally by users
    static void* operator new(size_t) = delete;
    static void* operator new[](size_t) = delete;
    // explicitly defining placement new so it can be used from inside the RTOS kernel but not externally (as its private)
    static void* operator new(size_t, void* ptr) noexcept {return ptr;}
    static void operator delete(void*, void*) noexcept {}
    // hiding the constructor from users; requiring indirect construction
    tcb_t(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size);
    // have the scheduler create the first dummy task to initialize the ready_tasks_start pointer
    // private create_task function that returns tcb_t* used internally
    static tcb_t* create_task(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size);
    static int task_count;
    // intrusive pointer instance  to track the state in a doubly linked list without using STL List
    node_t state_node;

public:
    task_t task = nullptr;
    void* params = nullptr;
    uint8_t priority = 0;
    exec_state_t state = SUSPENDED;
    const char* task_name = "task";
    task_stack_t stack;
    // wake up time for thread if its sleeping
    uint64_t wake_up_tick = 0;
    // our kernel forefully schedules low priority tasks if they've been starved for too long
    // last_tick_scheduled tracks that
    uint64_t last_tick_scheduled = 0;
    // helper to remove tasks from lists like ready_tasks, blocking_tasks, and suspended_tasks
    node_t* unlink_state_node();
    // helper to add tasks from lists like ready_tasks, blocking_tasks, and suspended_tasks
    node_t* link_state_node(node_t* insert_after);
    // public function exposed to user to create new rtos tasks -- returns a safe task_handle_t*
    static task_handle_t* rtos_task_create(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size); 

    friend class scheduler_t;
    friend class arena_pool_t;
};

class arena_pool_t {
protected:
    alignas(8) static uint8_t arena_pool[sizeof(tcb_t) * MAX_TASKS];
    static uint32_t arena_offset;
public:
    static tcb_t* allocate(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t size) {
        tcb_t* new_task = new (arena_pool_t::arena_pool + arena_pool_t::arena_offset) tcb_t(_task, _params, _priority,_task_name, size);
        if (new_task != nullptr) {
            arena_offset += sizeof(tcb_t);
        }
        return new_task;
    }
};

class task_group_t {
protected:
    tcb_t* tasks[MAX_TASKS];
    std::bitset<MAX_TASKS> starved_tasks;
    uint32_t starvation_period;
    uint8_t priority_level;
    tcb_t* most_starved_task;

public:
    task_group_t(uint8_t priority_level, uint32_t _starvation_period) :
    starved_tasks{_starved_tasks}, starvation_period{_starvation_period} {
        if (priority_level > IDLE_TASK_PRIORITY) {
            this->priority_level = priority_level;
        }
    }

    void update_starved_tasks() {
        uint32_t diff = 0;
        uint32_t max_diff = 0;
        for (int i = 0; i < MAX_TASKS; i++) {
            diff = current_tick - tasks[i]->last_tick_scheduled;
            if (diff > starvation_period) {
                starved_tasks[i].set();
                if (diff > max_diff) {
                    max_diff = diff;
                    most_starved_task = starved_task[i];
                }
            }
        }
    }

    const std::bitset<MAX_TASKS>& get_starved_tasks() { return starved_tasks; }

    tcb_t* get_most_starved_task() { return most_starved_task; }
};

#endif
