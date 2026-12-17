#ifndef SYNCHRONIZATION_H
#define SYNCHRONIZATION_H

#include <stdint.h>
#include "node.h"
#include "scheduler.h"
#include "rtos_task.h"
#include "tcb.h"

class rtos_mutex_t {
private:
    bool locked = false;
    // single owner for now
    tcb_t* owner = nullptr;
    // intrusive sentinel list of node_t objects that are waiting for the mutex
    node_t wait_list{};
    // mutex acquire condition
    static inline bool wait(void* ctx) {
        if (ctx == nullptr) {
            return true;
        }
        rtos_mutex_t* mutex = (rtos_mutex_t*)ctx;
        return mutex->locked;
    }
public:
    // attempt to acquire mutex; block up to timeout_ticks
    bool try_acquire_for(uint32_t timeout_ticks) {
        // set mutex_deadline if not set
        if (!scheduler_t::running_task->active_mutex) {
            scheduler_t::running_task->active_mutex = true;
            scheduler_t::running_task->mutex_deadline = scheduler_t::get_current_tick() + timeout_ticks;
        }
        // if timeout_ticks elapsed return false immediately
        if (scheduler_t::get_current_tick() >= scheduler_t::running_task->mutex_deadline) {
            scheduler_t::running_task->active_mutex = false;
            return false;   
        }
        // if unlocked return true immediately
        if (!locked) {
            scheduler_t::running_task->active_mutex = false;
            locked = true;
            owner = scheduler_t::running_task;
            return true;
        }
        // if locked insert running_task into wait_list and block for timeout_ticks
        scheduler_t::running_task->link_wait_node_before(wait_list.get_prev());
        scheduler_t::running_task->link_state_node_before(scheduler_t::blocking_tasks.get_prev());
        return false;
    }

    // non-blocking attempt to acquire mutex; returns immediately
    bool try_acquire() {
        // if unlocked return true immediately
        if (!locked) {
            scheduler_t::running_task->active_mutex = false;
            locked = true;
            owner = scheduler_t::running_task;
            return true;
        }
        // can't lock because mutex is already locked or invalid task handle passed
        return false;
    }

    // block until acquired
    bool acquire() {
        // this executes before task is blocked or after the scheduler unblocks the task by evaluating condition
        if (!locked) {
            scheduler_t::running_task->active_mutex = false;
            locked = true;
            owner = scheduler_t::running_task;
            return true;
        }
        // set the blocking condition
        scheduler_t::running_task->condition = condition_t(wait, this);
        // block indefinately
        rtos_task_t::_block(&scheduler_t::blocking_condition_tasks, BLOCKING);
        return false;
    }

    // give up the mutex immediately
    void release() {
        owner = nullptr;
        locked = false;
        wait_list.get_owner()->unlink_state_node();
        wait_list.get_owner()->link_state_node_before(scheduler_t::ready_tasks[wait_list.get_owner()->priority].get_prev());
        wait_list.get_owner()->unlink_wait_node();
    }

    bool is_locked() {
        return locked;
    }
};

class policy_t {
public:
    virtual void on_lock(void* addr, size_t size) const noexcept = 0; 
    virtual void on_unlock(void* addr, size_t size) const noexcept = 0; 
    virtual ~policy_t();
};

class software_policy_t : policy_t {
    void on_lock(void* addr, size_t size) const noexcept override {}
    void on_unlock(void* addr, size_t size) const noexcept override {}
};

class hardware_policy_t : policy_t {
    void on_lock(void* addr, size_t size) const noexcept override {
        // configure mpu regions to block access
    }
    void on_unlock(void* addr, size_t size) const noexcept override {
        // configure mpu regions to unblock access
    }
};

// RAII-based handle to the resource
template <typename T, class policy_t>
class locked_guard_t final {
private:
    rtos_mutex_t* mutex = nullptr;
    T* resource = nullptr;
    const policy_t* policy = nullptr;
    locked_guard_t() = delete; 

public:
    // created by locked resource
    locked_guard_t(rtos_mutex_t& mutex, T& res, const policy_t& p) noexcept;

    // single owner; no copying allowed!
    locked_guard_t(const locked_guard_t& other) = delete;
    locked_guard_t& operator=(const locked_guard_t& other) = delete;

    // moving allowed
    locked_guard_t(locked_guard_t&& other) {
        this->mutex = other.mutex;
        this->resource = other.resource;
        this->policy = other.policy;
        other.mutex = nullptr;
    }

    locked_guard_t&& operator=(locked_guard_t&& other) {
        this->mutex->release();
        this->resource = other.resource;
        this->policy = other.policy;
        this->mutex = other.mutex;
    }

    explicit operator bool() const noexcept {
        return this->mutex != nullptr;
    }

    T* operator->() {
        return this->resource;
    }

    T& operator*() {
        return this->*resource;
    }

    // release the mutex and unlock the memmory protection upon destruction
    ~locked_guard_t() noexcept {
        if (mutex != nullptr) {
            policy->on_unlock();
            mutex->release();
        }
    }
};

template <typename T, class policy_t>
class locked_resource_t {
private:
    T resource;
    rtos_mutex_t mutex;
    policy_t policy;

public:
    // if T is a complex resource requireing a non-default constructor 
    // this lets us construct the resource itself by passing in its variadic arguments
    template <typename... Args> explicit locked_resource_t(Args&&... args);

    // the mutex should live at a fixed RAM address
    // because its nodes reference each other by address which is assumed to be fixed
    // so no copying or moving allowed
    locked_resource_t(const locked_resource_t& other) = delete;
    locked_resource_t& operator=(const locked_resource_t& other) = delete;
    locked_resource_t& operator=(locked_resource_t&& other) = delete;
    locked_resource_t(locked_resource_t&& other) = delete;

    locked_guard_t<T, policy_t>* lock() {
        mutex.acquire();
        return locked_guard_t(mutex, resource, policy);
    }

    locked_guard_t<T, policy_t>* try_lock() {
        bool ret = mutex.try_acquire();
        if (ret) {
            return locked_guard(mutex, resource, policy);
        }
        return nullptr;
    }

    locked_guard_t<T, policy_t>* try_lock_for(uint32_t timeout_ticks) {
        bool ret = mutex.try_acquire_for(timeout_ticks);
        if (ret) {
            return locked_guard(mutex, resource, policy);
        }
        return nullptr;
    }
};

#endif
