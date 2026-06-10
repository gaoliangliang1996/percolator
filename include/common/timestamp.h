// include/common/timestamp.h
#pragma once
#include "types.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>

namespace percolator {

// Google TrueTime 模拟
class TrueTime {
public:
    struct TimeInterval {
        uint64_t earliest;
        uint64_t latest;
        
        TimeInterval() : earliest(0), latest(0) {}
        TimeInterval(uint64_t e, uint64_t l) : earliest(e), latest(l) {}
    };
    
    static TrueTime& GetInstance();
    
    TimeInterval Now() const;
    uint64_t GetCurrentTime();
    bool After(uint64_t t);
    
private:
    TrueTime() = default;
    mutable std::mutex mutex_;
    uint64_t last_time_ = 0;
};

// 单调递增时间戳分配器
class TimestampOracle {
public:
    static TimestampOracle& GetInstance();
    
    uint64_t GetNewTimestamp();
    uint64_t GetCurrentTimestamp() const;
    std::vector<uint64_t> GetNewTimestamps(int count);
    void WaitUntil(uint64_t timestamp);
    uint64_t GetPhysicalTime() { return TrueTime::GetInstance().GetCurrentTime(); }
    
private:
    TimestampOracle() = default;
    static std::atomic<uint64_t> current_timestamp_;
};

} // namespace percolator