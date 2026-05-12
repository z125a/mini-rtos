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

    for (uint32_t i = 1; i <= 3; i++) {
        rtos_err_t err = rtos_queue_send(&q, &i, RTOS_NO_WAIT);
        assert(err == RTOS_OK);
    }
    assert(rtos_queue_count(&q) == 3);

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
    assert(rtos_queue_count(&q) == 1);

    printf("  PASS: test_queue_peek\n");
}

static void test_queue_wraparound(void)
{
    rtos_queue_t q;
    uint32_t buf[3];
    rtos_queue_create(&q, sizeof(uint32_t), 3, buf);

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
