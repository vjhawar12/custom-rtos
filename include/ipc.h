#ifndef IPC_H
#define IPC_H

#include <stddef.h>
#include "synchronization.h"

template<typename T, size_t N>
class rtos_mpsc_queue_t {
private:
    T buffer[N]; // static storage
    size_t back; // push here
    size_t front; // pop from here
    size_t count; // 0 <= count <= N
    // each producer must take the lock before adding data and release it after
    // to avoid multiple producers trying to add different data to the same queue slot
    rtos_mutex_t mutex; 
    // intrusive linked list representing consumer tasks waiting to receive data
    node_t wait_list{}; 
    // intrusive linked list representing producer tasks waiting for empty slot to send data
    node_t full_list{}; 
    bool wait(void* ctx) {
        rtos_mpsc_queue_t<T, N>* obj = ctx;
        return obj->get_count() > 0 && obj->get_count() < N;
    }

public:
    // blocking method to attempt to add a item to the queue
    bool push(const T& item) {
        while (!mutex.acquire()) {
            
        }
        if (count == N) {
            mutex.release();
            wait_list.get_next()->get_owner()->link_wait_node_after(wait_list.get_prev());
            rtos_task_t::rtos_task_delay_until(condition_t(wait, this));
            while (!mutex.acquire()) {
            
            }
        }   
        buffer[back] = item;
        back = (back + 1) % N;
        count++;
        full_list.get_owner()->unlink_wait_node();
        mutex.release();
        return true;
    }

    // nonblocking attempt to add an item to the queue
    bool try_push(const T& item) {
        while (!mutex.acquire()) {
            
        }
        if (count == N) {
            mutex.release();
            return false;
        }
        buffer[back] = item;
        back = (back + 1) % N;
        count++;
        mutex.release();
        return true;
    }

    T pop() {
        
    }

    T try_pop() {

    }

    size_t get_count() {
        return this->count;
    }
};

#endif