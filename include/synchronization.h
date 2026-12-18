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
    bool try_acquire_for(uint32_t timeout_ticks); 
    // non-blocking attempt to acquire mutex; returns immediately
    bool try_acquire(); 
    // block until acquired
    bool acquire(); 
    // give up the mutex immediately
    void release();
    bool is_locked();
};

class policy_t {
public:
    virtual void on_lock(void* addr, size_t size) const noexcept = 0; 
    virtual void on_unlock(void* addr, size_t size) const noexcept = 0; 
    virtual ~policy_t();
};

class software_policy_t : public policy_t {
    void on_lock(void* addr, size_t size) const noexcept override {}
    void on_unlock(void* addr, size_t size) const noexcept override {}
};

class hardware_policy_t : public policy_t {
    void on_lock(void* addr, size_t size) const noexcept override; 
    void on_unlock(void* addr, size_t size) const noexcept override;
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

template <size_t M>
class semaphore_base_t {
private:
    bool wait(void* ctx) {
        semaphore_base_t* obj = ctx;
        return obj->get_count() > 0;
    }

    semaphore_base_t() = default;
    template<size_t N>
    friend class rtos_counting_semaphore_t;  
    friend class rtos_binary_semaphore_t;  

protected:
    uint32_t count = 0; // amount of available resources
    uint32_t max_count = M; // amount of total resources
    node_t wait_list{}; // intrusive list of nodes with sentinels to track waiting tasks

    semaphore_base_t(uint32_t initial_count) noexcept {
        if (initial_count > max_count) {
            initial_count = max_count;   
        }
    }

public:
    bool try_take() noexcept {
        if (count > 0) {
            count--;
            return true;
        }
        return false;
    }

    bool take() noexcept {
        if (count == 0) {
            rtos_task_t::rtos_task_delay_until(condition_t(wait, this));
            return false;
        }
        count--;
        return true;
    }

    bool give() noexcept {
        if (count < max_count) {
            count++;
            return true;
        }
        return false;
    }

    bool give_from_isr() {
        
    }

    uint32_t get_count() noexcept {
        return count;
    }
};

template<size_t MAX_COUNT>
class rtos_counting_semaphore_t final : public semaphore_base_t<MAX_COUNT> {
public:
    rtos_counting_semaphore_t(uint32_t initial_count = 0) noexcept : 
    semaphore_base_t<MAX_COUNT>(initial_count) {}
};

class rtos_binary_sempahore_t final : public semaphore_base_t<1> {
public:
    rtos_binary_sempahore_t(bool intially_signalled = 0) noexcept : 
    semaphore_base_t<1>(intially_signalled) {}
};

#endif
