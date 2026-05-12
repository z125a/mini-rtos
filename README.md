# MiniRTOS

一个类 FreeRTOS 的微内核实时操作系统模拟器，纯 C 实现。使用 POSIX pthread 模拟上下文切换，可在 Linux 上直接编译运行。

## 功能

- **任务管理** — 创建/删除/挂起/恢复/改优先级/延时
- **抢占式调度** — 位图索引就绪队列，高优先级抢占 + 同优先级时间片轮转
- **信号量** — 计数信号量，阻塞等待按优先级唤醒
- **互斥锁** — 递归锁定，优先级继承防止优先级反转
- **消息队列** — 环形缓冲区，阻塞收发带超时
- **软件定时器** — 单次/周期模式
- **事件组** — 32-bit 标志位，AND/OR 等待模式
- **内存管理** — first-fit 分配器，8 字节对齐，空闲块合并

## 构建

```bash
mkdir -p build && cd build
cmake ..
make -j$(nproc)
```

## 运行

```bash
# 运行演示程序
./rtos_demo

# 运行所有测试
ctest --output-on-failure

# 运行单个测试
./test_mem
./test_list
./test_queue_unit
./test_integration
```

## 项目结构

```
mini-rtos/
├── include/          # 头文件
│   ├── mini_rtos.h   # 统一入口（include 这一个即可）
│   ├── rtos_config.h # 配置宏
│   └── rtos_*.h      # 各模块 API
├── src/              # 内核实现
│   ├── rtos_*.c      # 各模块源码
│   └── port/posix/   # POSIX 移植层
├── tests/            # 测试
├── examples/         # 演示程序
└── docs/             # 设计文档
```

## 配置

编辑 `include/rtos_config.h`：

| 宏 | 默认值 | 说明 |
|----|--------|------|
| `RTOS_MAX_TASKS` | 16 | 最大任务数 |
| `RTOS_MAX_PRIORITIES` | 8 | 优先级级数（0=最低） |
| `RTOS_TICK_RATE_HZ` | 100 | Tick 频率（Hz） |
| `RTOS_TIME_SLICE_TICKS` | 10 | 同优先级时间片 |
| `RTOS_HEAP_SIZE` | 64KB | 堆大小 |

## API 速查

```c
// 任务
rtos_task_create(&handle, "name", func, param, priority, stack_size);
rtos_task_delete(handle);
rtos_task_delay(ticks);
rtos_task_yield();

// 信号量
rtos_semaphore_create(&sem, max_count, initial_count);
rtos_semaphore_take(&sem, timeout);
rtos_semaphore_give(&sem);

// 互斥锁
rtos_mutex_create(&mutex);
rtos_mutex_lock(&mutex, timeout);
rtos_mutex_unlock(&mutex);

// 队列
rtos_queue_create(&queue, item_size, capacity, buffer);
rtos_queue_send(&queue, &item, timeout);
rtos_queue_receive(&queue, &item, timeout);

// 定时器
rtos_timer_create(&timer, "name", mode, period, callback, param);
rtos_timer_start(&timer);

// 事件组
rtos_event_group_create(&eg);
rtos_event_group_set(&eg, bits);
rtos_event_group_wait(&eg, bits, wait_all, auto_clear, timeout);

// 内存
rtos_malloc(size);
rtos_free(ptr);
```

## 许可

学习用途，自由使用。
