cmake_minimum_required(VERSION 3.10)
project(mini-rtos C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Compiler flags
add_compile_options(-Wall -Wextra -g -O0)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Source files
set(RTOS_SOURCES
    src/rtos_task.c
    src/rtos_scheduler.c
    src/rtos_semaphore.c
    src/rtos_mutex.c
    src/rtos_queue.c
    src/rtos_timer.c
    src/rtos_event_group.c
    src/rtos_mem.c
    src/port/posix/rtos_port_posix.c
)

# Static library
add_library(mini_rtos STATIC ${RTOS_SOURCES})
target_link_libraries(mini_rtos pthread rt)

# Example application
add_executable(rtos_demo examples/main.c)
target_link_libraries(rtos_demo mini_rtos pthread rt)

# Tests
enable_testing()

add_executable(test_mem tests/test_mem.c)
target_link_libraries(test_mem mini_rtos pthread rt)
add_test(NAME test_mem COMMAND test_mem)

add_executable(test_list tests/test_list.c)
target_link_libraries(test_list mini_rtos pthread rt)
add_test(NAME test_list COMMAND test_list)

add_executable(test_queue_unit tests/test_queue_unit.c)
target_link_libraries(test_queue_unit mini_rtos pthread rt)
add_test(NAME test_queue_unit COMMAND test_queue_unit)

add_executable(test_integration tests/test_integration.c)
target_link_libraries(test_integration mini_rtos pthread rt)
add_test(NAME test_integration COMMAND test_integration)
set_tests_properties(test_integration PROPERTIES TIMEOUT 10)
