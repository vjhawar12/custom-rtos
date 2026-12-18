#include "synchronization.h"

void hardware_policy_t::on_lock(void* addr, size_t size) const noexcept {
    // configure mpu regions to block access
}

void hardware_policy_t::on_unlock(void* addr, size_t size) const noexcept {
    // configure mpu regions to unblock access
}
