#include "config.h"
#include "tcb.h"
#include <iostream>

void cli_task(void* params) {
    while (1) {
        
    }
}

int demo() {
    task_handle_t* cli_task_handle = tcb_t::rtos_task_create(&cli_task, nullptr, 5, "cli_task", 1024);
    if (cli_task_handle == nullptr) {
        std::cout << "Error creating cli task!" << std::endl;
    }    
}