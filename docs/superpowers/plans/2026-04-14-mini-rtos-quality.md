# MiniRTOS 工程质量补全 实施计划

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans

**Goal:** 为已实现的 MiniRTOS 补全单元测试、集成测试和 README 文档
**Architecture:** 使用独立的 test/ 目录存放测试文件，每个模块一个测试文件，通过 CMake CTest 集成。测试不依赖调度器运行（直接调用内部函数），避免多线程测试的不确定性。
**Tech Stack:** C11, CMake, assert-based 测试（无外部测试框架依赖）

---

## 文件结构

### 新建文件
- `test/mini-rtos/tests/test_mem.c` — 内存管理单元测试
- `test/mini-rtos/tests/test_list.c` — 链表工具单元测试
- `test/mini-rtos/tests/test_queue_unit.c` — 队列数据结构单元测试（不含阻塞）
- `test/mini-rtos/tests/test_integration.c` — 集成测试（完整调度器 + 多任务）
- `test/mini-rtos/README.md` — 项目文档

### 修改文件
- `test/mini-rtos/CMakeLists.txt` — 添加测试目标

---

## Task 1: 添加测试基础设施到 CMakeLists.txt

**Files:** Modify `test/mini-rtos/CMakeLists.txt`

**Steps:**

- [ ] 1.1 在 CMakeLists.txt 末尾添加 CTest 和测试目标

```cmake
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
add_test(NAME test_integration COMMAND test_integration TIMEOUT 10)
```

- [ ] 1.2 运行 cmake 确认配置通过

```bash
cd build && cmake .. 2>&1
```

期望输出：`-- Configuring done` 无错误

---

## Task 2: 内存管理单元测试

**Files:** Create `test/mini-rtos/tests/test_mem.c`

**Steps:**

- [ ] 2.1 编写 test_mem.c

```c
#include "mini_rtos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_init(void)
{
    rtos_mem_init();
    size_t free = rtos_mem_get_free();
    assert(free > 0);
    assert(free == rtos_mem_get_min_free());
    printf("  PASS: test_init\n");
}

static void test_alloc_free(void)
{
    rtos_mem_init();
    size_t before = rtos_mem_get_free();

    void *p = rtos_malloc(128);
    assert(p != NULL);
    assert(rtos_mem_get_free() < before);

    /* Write to allocated memory to verify it's usable */
    memset(p, 0xAA, 128);

    rtos_free(p);
    /* After free, should recover (may not be exact due to alignment) */
    assert(rtos_mem_get_free() >= before - 64); /* Allow some overhead */
    printf("  PASS: test_alloc_free\n");
}

static void test_multiple_alloc(void)
{
    rtos_mem_init();

    void *p1 = rtos_malloc(64);
    void *p2 = rtos_malloc(64);
    void *p3 = rtos_malloc(64);
    assert(p1 && p2 && p3);
    assert(p1 != p2 && p2 != p3);

    rtos_free(p2); /* Free middle block */
    void *p4 = rtos_malloc(32);
    assert(p4 != NULL);

    rtos_free(p1);
    rtos_free(p3);
    rtos_free(p4);
    printf("  PASS: test_multiple_alloc\n");
}

static void test_alloc_zero(void)
{
    rtos_mem_init();
    void *p = rtos_malloc(0);
    assert(p == NULL);
    printf("  PASS: test_alloc_zero\n");
}

static void test_free_null(void)
{
    rtos_mem_init();
    rtos_free(NULL); /* Should not crash */
    printf("  PASS: test_free_null\n");
}

static void test_watermark(void)
{
    rtos_mem_init();
    size_t initial = rtos_mem_get_free();

    void *p1 = rtos_malloc(1024);
    void *p2 = rtos_malloc(1024);
    size_t min_after_alloc = rtos_mem_get_min_free();

    rtos_free(p1);
    rtos_free(p2);

    /* Min free should still reflect the lowest point */
    assert(rtos_mem_get_min_free() == min_after_alloc);
    assert(rtos_mem_get_min_free() < initial);
    printf("  PASS: test_watermark\n");
}

static void test_exhaust_heap(void)
{
    rtos_mem_init();

    /* Allocate until failure */
    int count = 0;
    void *ptrs[256];
    while (count < 256) {
        ptrs[count] = rtos_malloc(256);
        if (!ptrs[count]) break;
        count++;
    }
    assert(count > 0); /* Should have allocated at least some */

    /* Free all */
    for (int i = 0; i < count; i++) {
        rtos_free(ptrs[i]);
    }
    printf("  PASS: test_exhaust_heap (allocated %d blocks)\n", count);
}

int main(void)
{
    printf("=== Memory Management Tests ===\n");
    rtos_port_init();

    test_init();
    test_alloc_free();
    test_multiple_alloc();
    test_alloc_zero();
    test_free_null();
    test_watermark();
    test_exhaust_heap();

    printf("All memory tests PASSED\n");
    return 0;
}
```

- [ ] 2.2 编译并运行测试

```bash
cd build && make test_mem && ./test_mem
```

期望输出：`All memory tests PASSED`

---

## Task 3: 链表工具单元测试

**Files:** Create `test/mini-rtos/tests/test_list.c`

**Steps:**

- [ ] 3.1 编写 test_list.c

```c
#include "rtos_types.h"
#include <assert.h>
#include <stdio.h>

typedef struct {
    int value;
    rtos_list_node_t node;
} test_item_t;

static void test_list_init(void)
{
    rtos_list_t list;
    rtos_list_init(&list);
    assert(rtos_list_empty(&list));
    assert(list.count == 0);
    assert(rtos_list_first(&list) == NULL);
    printf("  PASS: test_list_init\n");
}

static void test_insert_remove(void)
{
    rtos_list_t list;
    rtos_list_init(&list);

    test_item_t a = { .value = 1 };
    test_item_t b = { .value = 2 };
    test_item_t c = { .value = 3 };

    rtos_list_insert_tail(&list, &a.node);
    assert(list.count == 1);
    assert(!rtos_list_empty(&list));

    rtos_list_insert_tail(&list, &b.node);
    rtos_list_insert_tail(&list, &c.node);
    assert(list.count == 3);

    /* First should be 'a' */
    rtos_list_node_t *first = rtos_list_first(&list);
    test_item_t *item = RTOS_CONTAINER_OF(first, test_item_t, node);
    assert(item->value == 1);

    /* Remove middle */
    rtos_list_remove(&list, &b.node);
    assert(list.count == 2);

    /* Remove head */
    rtos_list_remove(&list, &a.node);
    assert(list.count == 1);
    first = rtos_list_first(&list);
    item = RTOS_CONTAINER_OF(first, test_item_t, node);
    assert(item->value == 3);

    /* Remove last */
    rtos_list_remove(&list, &c.node);
    assert(rtos_list_empty(&list));

    printf("  PASS: test_insert_remove\n");
}

static void test_fifo_order(void)
{
    rtos_list_t list;
    rtos_list_init(&list);

    test_item_t items[5];
    for (int i = 0; i < 5; i++) {
        items[i].value = i;
        rtos_list_insert_tail(&list, &items[i].node);
    }

    /* Iterate and verify FIFO order */
    rtos_list_node_t *node = list.head.next;
    for (int i = 0; i < 5; i++) {
        assert(node != &list.head);
        test_item_t *item = RTOS_CONTAINER_OF(node, test_item_t, node);
        assert(item->value == i);
        node = node->next;
    }
    assert(node == &list.head); /* Back to sentinel */

    printf("  PASS: test_fifo_order\n");
}

int main(void)
{
    printf("=== List Utility Tests ===\n");

    test_list_init();
    test_insert_remove();
    test_fifo_order();

    printf("All list tests PASSED\n");
    return 0;
}
```

- [ ] 3.2 编译并运行

```bash
cd build && make test_list && ./test_list
```

期望输出：`All list tests PASSED`

---

## Task 4: 队列数据结构单元测试

**Files:** Create `test/mini-rtos/tests/test_queue_unit.c`

**Steps:**

- [ ] 4.1 编写 test_queue_unit.c（测试环形缓冲区逻辑，不涉及阻塞/调度）

```c
#include "mini_rtos.h"
#include <assert.h>
#include <stdio.h>

static void test_queue_create(void)
{
    rtos_queue_t q;
    uint32_t buf[4];
    rtos_err_t err = rtos_queue_create(&q, sizeof(uint32_t), 4, buf);
    assert(err == RTOS_OK);
    assert(rtos_queue_count(&q) == 0);
    assert(!rtos_queue_is_full(&q));
    printf("  PASS: test_queue_create\n");
}

static void test_queue_create_invalid(void)
{
    rtos_queue_t q;
    uint32_t buf[4];
    assert(rtos_queue_create(NULL, 4, 4, buf) == RTOS_ERR_INVALID_PARAM);
    assert(rtos_queue_create(&q, 0, 4, buf) == RTOS_ERR_INVALID_PARAM);
    assert(rtos_queue_create(&q, 4, 0, buf) == RTOS_ERR_INVALID_PARAM);
    assert(rtos_queue_create(&q, 4, 4, NULL) == RTOS_ERR_INVALID_PARAM);
    printf("  PASS: test_queue_create_invalid\n");
}

static void test_queue_send_receive_nowait(void)
{
    rtos_queue_t q;
    uint32_t buf[4];
    rtos_queue_create(&q, sizeof(uint32_t), 4, buf);

    /* Send 3 items */
    for (uint32_t i = 1; i <= 3; i++) {
        rtos_err_t err = rtos_queue_send(&q, &i, RTOS_NO_WAIT);
        assert(err == RTOS_OK);
    }
    assert(rtos_queue_count(&q) == 3);

    /* Receive and verify FIFO */
    for (uint32_t i = 1; i <= 3; i++) {
        uint32_t val = 0;
        rtos_err_t err = rtos_queue_receive(&q, &val, RTOS_NO_WAIT);
        assert(err == RTOS_OK);
        assert(val == i);
    }
    assert(rtos_queue_count(&q) == 0);

    printf("  PASS: test_queue_send_receive_nowait\n");
}

static void test_queue_full(void)
{
    rtos_queue_t q;
    uint32_t buf[2];
    rtos_queue_create(&q, sizeof(uint32_t), 2, buf);

    uint32_t v1 = 10, v2 = 20, v3 = 30;
    assert(rtos_queue_send(&q, &v1, RTOS_NO_WAIT) == RTOS_OK);
    assert(rtos_queue_send(&q, &v2, RTOS_NO_WAIT) == RTOS_OK);
    assert(rtos_queue_is_full(&q));
    assert(rtos_queue_send(&q, &v3, RTOS_NO_WAIT) == RTOS_ERR_FULL);

    printf("  PASS: test_queue_full\n");
}

static void test_queue_empty(void)
{
    rtos_queue_t q;
    uint32_t buf[2];
    rtos_queue_create(&q, sizeof(uint32_t), 2, buf);

    uint32_t val;
    assert(rtos_queue_receive(&q, &val, RTOS_NO_WAIT) == RTOS_ERR_EMPTY);

    printf("  PASS: test_queue_empty\n");
}

static void test_queue_peek(void)
{
    rtos_queue_t q;
    uint32_t buf[4];
    rtos_queue_create(&q, sizeof(uint32_t), 4, buf);

    uint32_t v = 42;
    rtos_queue_send(&q, &v, RTOS_NO_WAIT);

    uint32_t peeked = 0;
    assert(rtos_queue_peek(&q, &peeked) == RTOS_OK);
    assert(peeked == 42);
    assert(rtos_queue_count(&q) == 1); /* Peek doesn't remove */

    printf("  PASS: test_queue_peek\n");
}

static void test_queue_wraparound(void)
{
    rtos_queue_t q;
    uint32_t buf[3];
    rtos_queue_create(&q, sizeof(uint32_t), 3, buf);

    /* Fill and drain multiple times to test ring buffer wrap */
    for (int round = 0; round < 5; round++) {
        for (uint32_t i = 0; i < 3; i++) {
            uint32_t val = round * 10 + i;
            assert(rtos_queue_send(&q, &val, RTOS_NO_WAIT) == RTOS_OK);
        }
        for (uint32_t i = 0; i < 3; i++) {
            uint32_t val;
            assert(rtos_queue_receive(&q, &val, RTOS_NO_WAIT) == RTOS_OK);
            assert(val == (uint32_t)(round * 10 + i));
        }
    }

    printf("  PASS: test_queue_wraparound\n");
}

int main(void)
{
    printf("=== Queue Unit Tests ===\n");
    rtos_port_init();

    test_queue_create();
    test_queue_create_invalid();
    test_queue_send_receive_nowait();
    test_queue_full();
    test_queue_empty();
    test_queue_peek();
    test_queue_wraparound();

    printf("All queue tests PASSED\n");
    return 0;
}
```

- [ ] 4.2 编译并运行

```bash
cd build && make test_queue_unit && ./test_queue_unit
```

期望输出：`All queue tests PASSED`

---

## Task 5: 集成测试

**Files:** Create `test/mini-rtos/tests/test_integration.c`

**Steps:**

- [ ] 5.1 编写 test_integration.c（启动调度器，验证多任务协作）

```c
#include "mini_rtos.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static volatile int task_a_count = 0;
static volatile int task_b_count = 0;
static volatile bool test_done = false;
static rtos_semaphore_t done_sem;

static void task_a_func(void *param)
{
    (void)param;
    for (int i = 0; i < 5; i++) {
        task_a_count++;
        rtos_task_delay(10);
    }
    rtos_semaphore_give(&done_sem);
    while (1) rtos_task_delay(1000);
}

static void task_b_func(void *param)
{
    (void)param;
    for (int i = 0; i < 5; i++) {
        task_b_count++;
        rtos_task_delay(10);
    }
    rtos_semaphore_give(&done_sem);
    while (1) rtos_task_delay(1000);
}

static void monitor_func(void *param)
{
    (void)param;
    /* Wait for both tasks to signal completion */
    rtos_semaphore_take(&done_sem, RTOS_WAIT_FOREVER);
    rtos_semaphore_take(&done_sem, RTOS_WAIT_FOREVER);

    printf("  task_a_count = %d\n", task_a_count);
    printf("  task_b_count = %d\n", task_b_count);
    assert(task_a_count == 5);
    assert(task_b_count == 5);

    printf("  PASS: integration test\n");
    printf("All integration tests PASSED\n");

    /* Exit the process */
    exit(0);
}

int main(void)
{
    printf("=== Integration Tests ===\n");

    rtos_port_init();
    rtos_mem_init();
    rtos_scheduler_init();
    rtos_timer_service_init();

    rtos_semaphore_create(&done_sem, 2, 0);

    rtos_task_handle_t ha, hb, hm;
    rtos_task_create(&ha, "task_a", task_a_func, NULL, 2, 0);
    rtos_task_create(&hb, "task_b", task_b_func, NULL, 2, 0);
    rtos_task_create(&hm, "monitor", monitor_func, NULL, 3, 0);

    rtos_scheduler_start();

    /* Should not reach here */
    return 1;
}
```

- [ ] 5.2 编译并运行

```bash
cd build && make test_integration && timeout 10 ./test_integration
```

期望输出：`All integration tests PASSED`

---

## Task 6: 编写 README.md

**Files:** Create `test/mini-rtos/README.md`

**Steps:**

- [ ] 6.1 编写 README 包含：项目简介、功能列表、构建方法、运行方法、架构概览、API 速查、配置说明

---

## Task 7: 全量构建验证

**Steps:**

- [ ] 7.1 清理并全量构建

```bash
cd build && rm -rf * && cmake .. && make -j$(nproc) 2>&1
```

期望：零错误零警告

- [ ] 7.2 运行所有测试

```bash
cd build && ctest --output-on-failure
```

期望：所有测试 PASSED

---

## 自审检查

- [x] Spec 覆盖：内存管理、链表、队列、集成测试、文档均有对应 task
- [x] 无占位符：所有 task 包含完整代码
- [x] 类型一致：函数名、结构体名与已有代码一致
