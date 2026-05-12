#include "mini_rtos.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_init(void)
{
    rtos_mem_init();
    size_t free_sz = rtos_mem_get_free();
    assert(free_sz > 0);
    assert(free_sz == rtos_mem_get_min_free());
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
    assert(rtos_mem_get_free() >= before - 64);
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
    assert(count > 0);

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
