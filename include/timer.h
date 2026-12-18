#ifndef TIMER_H
#define TIMER_H

class timer_base_t {
protected:
    // intrusive doubly linked list node for tasks waiting on this timer
    node_t node;
    // what to do upon timer period expiration
    timer_callback_t completion_callback;
    // arguments for the callback
    void* context;
    uint32_t reload_value_ticks;
    bool is_active;
    bool oneshot;
    timer_base_t() = default;
    friend class wall_timer_t;
    friend class exec_timer_t;
};

// tracks global system time; useful for timers shared between tasks
// increments with systick -- ms precision
// lives inside a global deadline-sorted list in scheduler_t
// reload <= 0 ==> oneshot
class wall_timer_t final : private timer_base_t {
private:
    uint32_t expiry_tick = 0;

public:
    wall_timer_t(task_handle_t* owner, timer_callback_t cb, void* ctx, uint32_t reload) :
    completion_callback(cb), context(ctx), reload_value_ticks(reload) {
        node.owner = (tcb_t*)owner;
        oneshot = reload > 0;
    }

    void start() {
        expiry_tick = scheduler_t::get_current_tick() + reload;
        is_active = true;
        node_t* wall_timer_head = scheduler_t::wall_timers.get_next();
        while (wall_timer_head != scheduler_t::wall_timers) {
            if (wall_timer_head->get_expiry_tick() <= expiry_tick) {
                break;
            }
            wall_timer_head = wall_timer_head.get_next();
        }
        // insert node before wall_timer_head
        node = node->link_before(wall_timer_head);
    }
};

// tracks per-task time; useful for high performance timing applications
// like worst case execution time specifically within a task
// uses a timer HAL; requires pointing it to a hardware timer
// lives in the tcb itself
class exec_timer_t final : private timer_base_t {

};

#endif
