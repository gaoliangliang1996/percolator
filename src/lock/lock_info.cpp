// src/lock/lock_info.cpp
#include "../../include/lock/lock_info.h"
#include "../../include/common/timestamp.h"
#include <sstream>

namespace percolator {

LockInfo::LockInfo()
    : start_timestamp(0), type(LockType::SECONDARY), ttl_ms(0),
      created_at_ms(0), is_deleted(false), dist_lock_type(DistLockType::MUTEX),
      reentrant_count(0), lease_id(0) {}

LockInfo::LockInfo(const std::string& k, const std::string& pk, Timestamp ts,
                   LockType t, int64_t ttl)
    : key(k), primary_key(pk), start_timestamp(ts), type(t), ttl_ms(ttl),
      created_at_ms(TimestampOracle::GetInstance().GetPhysicalTime()),
      is_deleted(false), dist_lock_type(DistLockType::MUTEX),
      reentrant_count(0), lease_id(0) {}

bool LockInfo::IsExpired() const {
    auto now = TimestampOracle::GetInstance().GetPhysicalTime();
    return now > (created_at_ms + ttl_ms);
}

bool LockInfo::IsDistributedLock() const {
    return !owner_id.empty();
}

std::string LockInfo::ToString() const {
    std::stringstream ss;
    ss << "LockInfo{key=" << key
       << ", primary=" << primary_key
       << ", start_ts=" << start_timestamp
       << ", type=" << (type == LockType::PRIMARY ? "PRIMARY" : "SECONDARY");
    
    if (IsDistributedLock()) {
        ss << ", owner=" << owner_id
           << ", dist_type=" << (dist_lock_type == DistLockType::MUTEX ? "MUTEX" :
                                 dist_lock_type == DistLockType::READ ? "READ" : "WRITE")
           << ", lease=" << lease_id
           << ", reentrant=" << reentrant_count;
    }
    
    ss << ", ttl=" << ttl_ms
       << ", created=" << created_at_ms
       << ", expired=" << (IsExpired() ? "yes" : "no")
       << "}";
    
    return ss.str();
}

LockInfo LockInfo::ForDistributedLock(const std::string& resource_id,
                                       const std::string& owner,
                                       LeaseId lease,
                                       DistLockType lock_type,
                                       int64_t ttl_ms) {
    LockInfo info;
    info.key = resource_id;
    info.primary_key = resource_id;
    info.start_timestamp = lease;
    info.type = LockType::PRIMARY;
    info.ttl_ms = ttl_ms;
    info.created_at_ms = TimestampOracle::GetInstance().GetPhysicalTime();
    info.owner_id = owner;
    info.dist_lock_type = lock_type;
    info.lease_id = lease;
    info.reentrant_count = 1;
    return info;
}

} // namespace percolator