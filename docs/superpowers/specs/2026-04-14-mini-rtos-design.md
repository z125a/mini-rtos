# MiniRTOS 设计文档

## 1. 概述

MiniRTOS 是一个类 FreeRTOS 的微内核实时操作系统模拟器，纯 C 实现，平台无关设计。使用 POSIX pthread 模拟硬件上下文切换和 tick 中断，可在 Linux 上直接编译运行。目标是学习 RTOS 内核原理，后续可移植到真实 MCU。

## 2. 需求

### 2.1 功能需求
- 任务管理：创建、删除、挂起、恢复、改优先级、延时
- 调度器：抢占式优先级调度 + 同优先级时间片轮转
- 信号量：计数信号量 / 二值信号量，支持阻塞等待（带超时）
- 互斥锁：支持递归锁定、优先级继承
- 消息队列：FIFO 环形缓冲区，支持阻塞收发（带超时）
- 软件定时器：单次 / 周期模式
- 事件组：32-bit 事件标志，支持 AND/OR 等待模式
- 内存管理：first-fit 内存池分配器

### 2.2 非功能需求
- 纯 C11 标准
- 平台无关内核 + 可替换的移植层（port layer）
- 当前移植层：POSIX（Linux）
- 静态分配为主（TCB 池、定时器数组），减少动态内存依赖
- 可通过宏配置关键参数

## 3. 方案选型

| 方案 | 模拟机制 | 优点 | 缺点 |
|------|---------|------|------|
| A. pthread（选定） | 每任务一个 pthread + sem 控制调度 | 实现简单，调试方便（gdb 多线程） | 与真实上下文切换差异大 |
| B. ucontext | swapcontext() 协程切换 | 最接近真实单核行为，无竞态 | macOS 已废弃，调试只见一个线程 |
| C. setjmp/longjmp | 手动栈切换 | 最轻量，接近裸机 port | 需平台 hack，实现复杂 |

选择方案 A，理由：学习/模拟目的下，易理解和调试是首要目标。

## 4. 架构

```
mini-rtos/
├── CMakeLists.txt
├── include/
│   ├── mini_rtos.h            # 统一入口头文件
│   ├── rtos_config.h           # 配置宏
│   ├── rtos_types.h            # 基础类型、链表、错误码
│   ├── rtos_task.h             # 任务管理 API + TCB 定义
│   ├── rtos_scheduler.h        # 调度器 API
│   ├── rtos_semaphore.h        # 信号量 API
│   ├── rtos_mutex.h            # 互斥锁 API
│   ├── rtos_queue.h            # 消息队列 API
│   ├── rtos_timer.h            # 软件定时器 API
│   ├── rtos_event_group.h      # 事件组 API
│   ├── rtos_mem.h              # 内存管理 API
│   └── rtos_port.h             # 移植层接口
├── src/
│   ├── rtos_task.c
│   ├── rtos_scheduler.c
│   ├── rtos_semaphore.c
│   ├── rtos_mutex.c
│   ├── rtos_queue.c
│   ├── rtos_timer.c
│   ├── rtos_event_group.c
│   ├── rtos_mem.c
│   └── port/posix/
│       └── rtos_port_posix.c   # POSIX 移植层实现
├── examples/
│   └── main.c                  # 演示程序
└── docs/
    └── superpowers/specs/
        └── 2026-04-14-mini-rtos-design.md
```

## 5. 核心模块设计

### 5.1 调度器（rtos_scheduler）
- 数据结构：每个优先级一个就绪链表 `ready_lists[RTOS_MAX_PRIORITIES]`
- 位图索引：`ready_bitmap` 标记哪些优先级有就绪任务，O(1) 查找最高优先级
- 时间片轮转：同优先级任务共享时间片（`RTOS_TIME_SLICE_TICKS`），到期后轮转到链表下一个
- 延时列表：`delay_list` 存放延时/超时阻塞的任务，每 tick 检查到期
- Idle 任务：优先级 0，调度器启动时自动创建

### 5.2 任务管理（rtos_task）
- TCB 静态池：`task_pool[RTOS_MAX_TASKS]`，避免动态分配
- 状态机：READY → RUNNING → BLOCKED/SUSPENDED → READY
- 每个 TCB 包含两个链表节点：`state_node`（就绪/等待队列）和 `delay_node`（延时队列）
- 支持 `block_obj` 指针记录阻塞在哪个同步对象上

### 5.3 信号量（rtos_semaphore）
- 计数信号量，`count` / `max_count`
- 等待队列按优先级排序唤醒（give 时遍历找最高优先级等待者）
- 支持超时阻塞

### 5.4 互斥锁（rtos_mutex）
- 记录 `owner` 和 `lock_count`（支持递归锁定）
- 优先级继承：当高优先级任务等待低优先级持有者时，临时提升持有者优先级
- unlock 时恢复 `base_priority`

### 5.5 消息队列（rtos_queue）
- 环形缓冲区：用户提供 buffer，copy 语义收发
- 双等待队列：`send_wait`（队列满时阻塞发送者）、`recv_wait`（队列空时阻塞接收者）
- 发送成功后唤醒一个接收者，接收成功后唤醒一个发送者

### 5.6 软件定时器（rtos_timer）
- 静态数组 `timer_list[RTOS_MAX_TIMERS]`
- 在 `rtos_scheduler_tick()` 中调用 `rtos_timer_tick()` 检查到期
- 支持单次（ONE_SHOT）和周期（PERIODIC）模式
- 回调在 tick 上下文中执行（简化实现，非独立任务）

### 5.7 事件组（rtos_event_group）
- 32-bit `bits` 标志位
- 等待模式：AND（所有位都满足）/ OR（任一位满足）
- 可选 auto_clear：匹配后自动清除等待的位
- set 时遍历等待列表，唤醒所有匹配的任务

### 5.8 内存管理（rtos_mem）
- 静态堆数组 `heap[RTOS_HEAP_SIZE]`
- first-fit 分配，8 字节对齐
- 释放时前后合并相邻空闲块
- 水位线追踪（`min_free_bytes`）

### 5.9 移植层（rtos_port_posix）
- 每个 RTOS 任务 = 一个 detached pthread
- 用 POSIX unnamed semaphore 控制任务运行/挂起
- 上下文切换 = `sem_post(to) + sem_wait(from)`
- 临界区 = `pthread_mutex_t`
- Tick = `timer_create(CLOCK_REALTIME)` + `SIGALRM`，频率由 `RTOS_TICK_RATE_HZ` 配置

## 6. 配置参数

| 宏 | 默认值 | 说明 |
|----|--------|------|
| RTOS_MAX_TASKS | 16 | 最大任务数 |
| RTOS_MAX_PRIORITIES | 8 | 优先级级数（0=最低） |
| RTOS_TICK_RATE_HZ | 100 | Tick 频率 |
| RTOS_TIME_SLICE_TICKS | 10 | 同优先级时间片 |
| RTOS_DEFAULT_STACK_SIZE | 4096 | 默认栈大小 |
| RTOS_HEAP_SIZE | 64KB | 堆大小 |
| RTOS_MAX_TIMERS | 8 | 最大定时器数 |
| RTOS_TASK_NAME_LEN | 16 | 任务名最大长度 |

## 7. 数据流

```
Producer Task ──send──> Queue ──receive──> Consumer Task
                                              │
                                         event_set(0x01)
                                              │
                                              v
                                         Worker Task
                                         mutex_lock()
                                         counter++
                                         mutex_unlock()
                                         sem_give()
                                              │
                                              v
                                         SemTask
                                         sem_take()
                                         print counter

Tick Timer (SIGALRM) ──> rtos_scheduler_tick()
                              │
                              ├── process_delay_list()
                              ├── rtos_timer_tick()
                              └── time_slice check → reschedule
```

## 8. 错误处理
- 所有 API 返回 `rtos_err_t` 枚举
- 阻塞操作支持超时返回 `RTOS_ERR_TIMEOUT`
- 参数校验返回 `RTOS_ERR_INVALID_PARAM`
- 资源耗尽返回 `RTOS_ERR_NO_MEMORY` / `RTOS_ERR_FULL`

## 9. 已知限制
- POSIX 模拟层的上下文切换不是原子的（pthread 调度由 OS 控制）
- 定时器回调在 tick 信号处理上下文中执行，不能调用阻塞 API
- 信号处理函数中调用 printf 不是 async-signal-safe（demo 用途可接受）
- 没有 MPU/内存保护
- 没有 tickless idle 模式

## 10. 后续扩展方向
- 添加 ucontext port 层（方案 B）
- 添加单元测试
- 添加 tickless idle 低功耗模式
- 移植到 ARM Cortex-M（真实硬件 port）
- 添加任务通知（Task Notification）机制
- 添加运行时统计（CPU 占用率、栈水位线检测）
