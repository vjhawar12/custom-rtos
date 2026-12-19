#ifndef TCB_H
#define TCB_H

#include <functional>
#include <stdint.h>
#include <stddef.h>
#include "config.h"
#include "node.h"
#include "scheduler.h"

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

class stack_pool_t {
protected:
    alignas(8) static uint8_t stack_buffer[STACK_POOL_SIZE];
    static uint32_t total_bytes_used;
};

struct cpu_regs_t {
    uint32_t r4;
    uint32_t r5;
    uint32_t r6;
    uint32_t r7;
    uint32_t r8;
    uint32_t r9;
    uint32_t r10;
    uint32_t r11;
    uint32_t r0;
    uint32_t r1;
    uint32_t r2;
    uint32_t r3;
    uint32_t r12;
    uint32_t lr;
    uint32_t pc;
    uint32_t xpsr;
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

    uint32_t get_sp() {return (uint32_t)sp;}
    void set_sp(uint8_t* new_sp) {sp = new_sp;}
    bool allocated_successfully() {return allocation_successful;}
    // debug method to inspect register values with debugger
    const cpu_regs_t* debug_frame() const;
};

class arena_pool_t;

extern "C" void PendSV_Handler();

class condition_t {
private:
    typedef bool(*cond_fn_t)(void*);
    cond_fn_t cond_fn;
    void* args;
public:
    static inline bool default_condition(void* ctx) {
        (void)ctx;
        return true;
    }
    condition_t() {
        this->cond_fn = default_condition;
        this->args = nullptr;
    }
    condition_t(cond_fn_t cond_fn, void* args) {
        this->cond_fn = cond_fn;
        this->args = args;
    }
    bool operator()() const {
        return this->cond_fn(this->args);
    }
};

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
    // intrusive pointer instance to track the state in a doubly linked list without using STL List
    node_t<tcb_t> state_node{};
    // intrusive pointer instance to track when task is waiting for an event
    node_t<tcb_t> wait_node{};
    node_t<timer_base_t> exec_timers{};

public:
    task_t task = nullptr;
    void* params = nullptr;
    uint8_t priority = 0;
    exec_state_t state = SUSPENDED;
    const char* task_name = "task";
    task_stack_t stack;
    // wake up time for thread if its sleeping
    uint64_t wake_up_tick = 0;
    // deadline while waiting for a mutex
    uint64_t mutex_deadline = 0;
    // task actively waiting for mutex
    bool active_mutex = false;
    // use if blocking based until condition true
    condition_t condition;
    // our kernel forefully schedules low priority tasks if they've been starved for too long
    // last_tick_scheduled and starvation_period tracks that
    uint64_t last_tick_scheduled = 0;
    uint32_t starvation_period = 0;
    // helper to remove tasks from lists like ready_tasks, blocking_tasks, and suspended_tasks
    node_t<tcb_t>* unlink_state_node();
    // helper to remove tasks from mutex waiting lists
    node_t<tcb_t>* unlink_wait_node();
    // helpers to add tasks from lists like ready_tasks, blocking_tasks, and suspended_tasks
    node_t<tcb_t>* link_state_node_before(node_t<tcb_t>* target);
    node_t<tcb_t>* link_state_node_after(node_t<tcb_t>* target);
    // helpers to add tasks from mutex waiting lists
    node_t<tcb_t>* link_wait_node_before(node_t<tcb_t>* target);
    node_t<tcb_t>* link_wait_node_after(node_t<tcb_t>* target);
    // public function exposed to user to create new rtos tasks -- returns a safe task_handle_t*
    static task_handle_t* rtos_task_create(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size); 
    friend class scheduler_t;
    friend class arena_pool_t;
    template <timer_mode_t mode, uint32_t deadline>
    friend class exec_timer_t;
    friend void ::PendSV_Handler(void);
};


#endif
