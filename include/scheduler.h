#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "config.h"
#include <bitset>
#include <stdint.h>

extern "C" void SysTick_Handler();
class tcb_t;
class node_t;

class scheduler_t {
private:
    // ready_tasks is a static array of lists where each index corresponds to a priority level
    // and each list contains tasks that are ready to run at that priority level
    static node_t* ready_tasks[MAX_PRIORITY + 1];
    // ready_tasks_bitmap is a static bitset that tracks which priority levels have ready tasks
    // we will use this bitmap to quickly find the highest priority ready task to run
    static std::bitset<MAX_PRIORITY + 1> ready_tasks_bitmap;
    // blocking and suspended tasks don't need an array of lists because they're not meant to be sorted by priority
    // so we can just use a single list for each and insert elements based on wake up time for blocking tasks
    // and insertion order for suspended tasks
    static tcb_t* blocking_tasks_start;
    static tcb_t* suspended_tasks_start;
    // running_task is a pointer to the currently running task
    // and next_task_to_run is a pointer to the next task that will be scheduled to run
    static tcb_t* running_task; 
    static tcb_t* next_task_to_run;
    static tcb_t* idle_task_handle;
    static uint64_t current_tick;
    static bool scheduler_started; 

    static void select_next_task();
    // tcb_t can see the private members of scheduler_t so it can access the ready_tasks array and bitmap
    // but other classes shouldn't be able to see the private members of scheduler_t 
    friend class tcb_t;
    friend void ::SysTick_Handler();

public:
    // scheduler start should be called after all tasks have been created and the scheduler is ready to start running tasks
    // and should create the idle task and start the first task in the ready_tasks array of highest priority
    static bool scheduler_start();
    
};

#endif
