// percolator/include/storage/storage_interface.h
#pragma once
#include "../common/types.h"
#include "../lock/lock_info.h"
#include <vector>
#include <map>

namespace percolator {

// 数据版本
struct DataVersion {
    std::string value;
    Timestamp timestamp;
    bool is_deleted;
    
    DataVersion() : timestamp(0), is_deleted(false) {}
    DataVersion(const std::string& v, Timestamp ts, bool del = false)
        : value(v), timestamp(ts), is_deleted(del) {}
};

// 写记录
struct WriteRecord {
    Timestamp start_timestamp;
    Timestamp commit_timestamp;
    std::string value;
    bool is_delete;
};

// 存储接口 (底层)
class StorageInterface {
public:
    virtual ~StorageInterface() = default;
    
    // ============== 数据操作 ==============
    virtual Result<bool> Get(const std::string& key, std::string& value, Timestamp snapshot_ts) = 0;
    virtual Result<bool> Put(const std::string& key, const std::string& value, Timestamp timestamp) = 0;
    virtual Result<bool> Delete(const std::string& key, Timestamp timestamp) = 0;
    
    // ============== 锁操作 ==============
    virtual Result<bool> AddLock(const LockInfo& lock) = 0;
    virtual Result<bool> RemoveLock(const std::string& key, Timestamp start_ts) = 0;
    virtual Result<LockInfo> GetLock(const std::string& key) = 0;
    virtual Result<int> RemoveLocksForTransaction(Timestamp start_ts) = 0;
    
    // ============== 写记录操作 ==============
    virtual Result<bool> AddWriteRecord(const std::string& key, const WriteRecord& record) = 0;
    virtual Result<WriteRecord> GetWriteRecord(const std::string& key) = 0;
    virtual Result<bool> HasWriteConflict(const std::string& key, Timestamp start_ts) = 0;
    
    // ============== 统计 ==============
    virtual size_t GetKeyCount() const = 0;
    virtual size_t GetLockCount() const = 0;
};

} // namespace percolator