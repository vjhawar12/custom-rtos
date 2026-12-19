#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include "node.h"
#include "scheduler.h"
#include "tcb.h"

enum class timer_mode_t : bool {
    ONESHOT = 0,
    PERIODIC = 1
};

typedef void(*timer_callback_t)(void*);

template <timer_mode_t mode, uint32_t duration>
class wall_timer_t;

class timer_base_t {
private:
    timer_base_t(timer_callback_t cb, void* ctx) : completion_callback(cb), context(ctx) {}
    template <timer_mode_t mode, uint32_t duration>
    friend class wall_timer_t; 
    template <timer_mode_t mode, uint32_t deadline>
    friend class exec_timer_t;

protected:
    // intrusive doubly linked list node for tasks waiting on this timer
    node_t<timer_base_t> node;
    // what to do upon timer period expiration
    timer_callback_t completion_callback;
    // arguments for the callback
    void* context;
    bool is_active;
    uint32_t expiry_tick;

    void start(node_t<timer_base_t>* timer_head, uint32_t _expiry_tick) {
        expiry_tick = _expiry_tick;
        is_active = true;
        node_t<timer_base_t>* head = timer_head->get_next();
        while (head != timer_head) {
            if (head->get_owner()->expiry_tick <= expiry_tick) {
                break;
            }
            head = head->get_next();
        }
        // insert node before wall_timer_head
        node.link_before(head);
    }

    void stop(node_t<timer_base_t>* timer_head) {
        node.unlink();
        is_active = false;
    }
};

// tracks global system time; useful for timers shared between tasks
// increments with systick -- ms precision
// lives inside a global deadline-sorted list in scheduler_t
// reload <= 0 ==> oneshot
template <timer_mode_t mode, uint32_t duration>
class wall_timer_t final : private timer_base_t {
public:
    wall_timer_t(task_handle_t* owner, timer_callback_t cb, void* ctx) {
        timer_base_t(cb, ctx);
        node = node_t(owner);
    }

    void start() {
        timer_base_t::start(
            scheduler_t::wall_timers<mode, duration>,
            scheduler_t::get_current_tick() + duration
        );
    }

    void reset() {
        if (mode == timer_mode_t::PERIODIC) {
            stop();
            start();
        }
    }
};

// tracks per-task time; useful for high performance timing applications
// like worst case execution time specifically within a task
// uses a timer HAL; requires pointing it to a hardware timer
// lives in the tcb itself
template <timer_mode_t mode, uint32_t deadline>
class exec_timer_t final : private timer_base_t {
private:
    tcb_t* owner;

public:
    exec_timer_t(tcb_t* _owner, timer_callback_t cb, void* ctx) : owner(_owner) {
        timer_base_t(cb, ctx);
        node = node_t(owner);
    }

    void start() {
        timer_base_t::start(
            owner->exec_timers,
            deadline
        );
    }

    void reset() {
        if (mode == timer_mode_t::PERIODIC) {
            stop();
            start();
        }
    }
};

#endif

