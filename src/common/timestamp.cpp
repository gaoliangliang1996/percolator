// src/common/timestamp.cpp
#include "../../include/common/timestamp.h"

namespace percolator {

// 静态成员初始化
std::atomic<uint64_t> TimestampOracle::current_timestamp_{1};

TimestampOracle& TimestampOracle::GetInstance() {
    static TimestampOracle instance;
    return instance;
}

uint64_t TimestampOracle::GetNewTimestamp() {
    return current_timestamp_.fetch_add(1, std::memory_order_acq_rel) + 1;
}

uint64_t TimestampOracle::GetCurrentTimestamp() const {
    return current_timestamp_.load(std::memory_order_acquire);
}

std::vector<uint64_t> TimestampOracle::GetNewTimestamps(int count) {
    std::vector<uint64_t> timestamps;
    uint64_t base = current_timestamp_.fetch_add(count, std::memory_order_acq_rel);
    for (int i = 1; i <= count; i++) {
        timestamps.push_back(base + i);
    }
    return timestamps;
}

void TimestampOracle::WaitUntil(uint64_t timestamp) {
    while (current_timestamp_.load(std::memory_order_acquire) < timestamp) {
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
}

// TrueTime 实现
TrueTime::TimeInterval TrueTime::Now() const {
    auto now = std::chrono::system_clock::now();
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(
        now.time_since_epoch()).count();
    return {static_cast<uint64_t>(us), static_cast<uint64_t>(us + 2)};
}

uint64_t TrueTime::GetCurrentTime() {
    std::lock_guard<std::mutex> lock(mutex_);
    auto now = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if (now <= last_time_) {
        now = last_time_ + 1;
    }
    last_time_ = now;
    return static_cast<uint64_t>(now);
}

bool TrueTime::After(uint64_t t) {
    return GetCurrentTime() > t;
}

TrueTime& TrueTime::GetInstance() {
    static TrueTime instance;
    return instance;
}

} // namespace percolator