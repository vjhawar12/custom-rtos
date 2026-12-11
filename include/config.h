#ifndef CONFIG_H
#define CONFIG_H

#define MAX_TASKS 32
#define MAX_PRIORITY (MAX_TASKS - 1)
// the idle task is the only one with priority 0 
#define IDLE_TASK_PRIORITY 0
#define MIN_PRIORITY 1

#ifndef STACK_POOL_SIZE
#define STACK_POOL_SIZE 40000
#endif

#endif