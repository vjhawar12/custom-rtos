#ifndef CPU_PORT_H
#define CPU_PORT_H

static inline __attribute__((always_inline)) uint32_t get_psp(void) {
    uint32_t result;
    __asm__ volatile ("MRS %0, PSP" : "=r" (result));
    return result;
}

static inline __attribute__((always_inline)) void set_psp(uint32_t top_of_stack) {
    __asm__ volatile ("MSR PSP, %0" : : "r" (top_of_stack));
}


#endif
