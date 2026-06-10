// src/distributed_lock/distributed_lock.cpp
#include "../../include/distributed_lock/distributed_lock.h"
#include "../../include/common/timestamp.h"

namespace percolator {

LockHolder::LockHolder()
    : lock_id(""), owner_id(""), resource_id(""), lock_type(DistLockType::MUTEX),
      lease_id(0), ttl_ms(0), acquired_at_ms(0), expire_at_ms(0), reentrant_count(0) {}

bool LockHolder::IsExpired() const {
    auto now = TimestampOracle::GetInstance().GetPhysicalTime();
    return now > expire_at_ms;
}

std::string LockHolder::ToString() const {
    return "LockHolder{resource=" + resource_id +
           ", owner=" + owner_id +
           ", type=" + (lock_type == DistLockType::MUTEX ? "MUTEX" :
                        lock_type == DistLockType::READ ? "READ" : "WRITE") +
           ", lease=" + std::to_string(lease_id) +
           ", expire=" + std::to_string(expire_at_ms) +
           ", reentrant=" + std::to_string(reentrant_count) + "}";
}

} // namespace percolator