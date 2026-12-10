#include <stdint.h>
#include <stddef.h>
#include <new>

#define MAX_TASKS 32
#define MAX_PRIORITY (MAX_TASKS - 1)
#define MIN_PRIORITY 0

#ifndef STACK_POOL_SIZE
#define STACK_POOL_SIZE 40000
#endif

class tcb_t; 

tcb_t* ready_tasks_start;
tcb_t* blocking_tasks_start;
tcb_t* suspended_tasks_start;

static int task_count;
static uint8_t stack_pool[STACK_POOL_SIZE]; 
static uint32_t stack_pool_start;
constexpr static uint32_t stack_pool_end = STACK_POOL_SIZE; 

static uint8_t tcb_arena[sizeof(tcb_t)]; 
static uint32_t tcb_arena_start;
constexpr static uint32_t tcb_arena_end = MAX_TASKS * sizeof(tcb_t); 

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

class tcb_t {
private:
    // forbidding heap allocation of tcb_t structure both inside the RTOS kernel and externally by users
    static void* operator new(size_t) = delete;
    static void* operator new[](size_t) = delete;
    // explicitly defining placement new so it can be used from inside the RTOS kernel but not externally (as its private)
    static void* operator new(size_t, void* ptr) noexcept {return ptr;}
    static void operator delete(void*, void*) noexcept {}

    tcb_t(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) : 
    task{_task}, params{_params}, task_name{_task_name}, size{_size} {
        if (task_count == 0) {
            this->state_node_next = this;
            this->state_node_prev = this;
            ready_tasks_start = this;
            task_count++;
        }
        else if (task_count >= MAX_TASKS || stack_pool + size > stack_end) {
            priority = MIN_PRIORITY;
        } else {
            task_count++;
            priority = _priority % (MAX_PRIORITY - 1);
            stack_start = &stack_pool[stack_pool_start]; 
            stack_end = &stack_pool[stack_pool_start + size];
            stack_start += size;
            state = READY;
        }
    }

    task_handle_t* unlink() {
        this->state_node_prev->state_node_next = this->state_node_next; 
        this->state_node_next->state_node_prev = this->state_node_prev;
        this->state_node_next = nullptr;
        this->state_node_prev = nullptr;
        return reinterpret_cast<task_handle_t*>(this);
    }

    task_handle_t* link(tcb_t* insert_after) {
        tcb_t** prev = &(insert_after->state_node_prev);
        tcb_t** next = &(insert_after->state_node_next);
        this->state_node_prev = *prev;
        this->state_node_next = *next;
        (*prev)->state_node_next = this; 
        (*next)->state_node_prev = this; 
        return reinterpret_cast<task_handle_t*>(this); 
    }
                
public:
    task_t task = nullptr;
    void* params = nullptr;
    uint8_t priority = 0;
    exec_state_t state = SUSPENDED;
    const char* task_name = "task"; 
    uint32_t size;
    uint8_t *stack_start;  
    uint8_t *stack_end;   
    // intrusive pointers to track the state in a doubly linked list without using STL List
    tcb_t* state_node_next = nullptr;
    tcb_t* state_node_prev = nullptr; 

    static task_handle_t* create_task(task_t _task, void* _params, uint8_t _priority, const char* _task_name, uint32_t _size) {
        tcb_t* new_task = new (tcb_arena + tcb_arena_start) tcb_t(_task, _params, _priority, _task_name, _size); 
        tcb_arena_start += sizeof(tcb_t);
        return new_task->link(ready_tasks_start->state_node_prev);  
    }
}; 

