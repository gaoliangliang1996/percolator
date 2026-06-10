# percolator/CMakeLists.txt
cmake_minimum_required(VERSION 3.15)
project(Percolator)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")

# 查找 RocksDB
find_package(PkgConfig REQUIRED)
pkg_check_modules(ROCKSDB REQUIRED rocksdb)

# 查找其他依赖
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)
find_package(BZip2 REQUIRED)
# find_package(lz4 REQUIRED)
# find_package(zstd REQUIRED)

pkg_check_modules(lz4 REQUIRED IMPORTED_TARGET liblz4)
pkg_check_modules(zstd REQUIRED IMPORTED_TARGET libzstd)

# 包含目录
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories(${ROCKSDB_INCLUDE_DIRS})

# 源文件列表
set(PERCOLATOR_SOURCES
    # common
    src/common/timestamp.cpp
    src/common/errors.cpp
    
    # lock
    src/lock/lock_info.cpp
    src/lock/lock_manager.cpp
    
    # distributed_lock
    src/distributed_lock/distributed_lock.cpp
    src/distributed_lock/mutex_lock.cpp
    src/distributed_lock/reentrant_lock.cpp
    src/distributed_lock/rw_lock.cpp
    src/distributed_lock/lease_manager.cpp
    src/distributed_lock/lock_factory.cpp
    
    # transaction
    src/transaction/two_phase_commit.cpp
    src/transaction/participant.cpp
    src/transaction/tcc.cpp
    
    # integration
    src/integration/transaction_manager.cpp
    
    # storage
    src/storage/percolator_storage.cpp
    src/storage/rocksdb_storage.cpp
)

# 创建静态库
add_library(percolator STATIC ${PERCOLATOR_SOURCES})
target_include_directories(percolator PUBLIC 
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${ROCKSDB_INCLUDE_DIRS}
)
target_link_libraries(percolator 
    Threads::Threads
    ${ROCKSDB_LIBRARIES}
    ZLIB::ZLIB
    BZip2::BZip2
    PkgConfig::lz4
    PkgConfig::zstd
)

# 测试可执行文件
add_executable(test_storage test/test_storage.cpp)
target_link_libraries(test_storage percolator Threads::Threads ${ROCKSDB_LIBRARIES})

add_executable(test_distributed_lock test/test_distributed_lock.cpp)
target_link_libraries(test_distributed_lock percolator Threads::Threads ${ROCKSDB_LIBRARIES})

add_executable(test_transaction test/test_transaction.cpp)
target_link_libraries(test_transaction percolator Threads::Threads ${ROCKSDB_LIBRARIES})

add_executable(test_integration test/test_integration.cpp)
target_link_libraries(test_integration percolator Threads::Threads ${ROCKSDB_LIBRARIES})

# 安装
install(TARGETS percolator DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)