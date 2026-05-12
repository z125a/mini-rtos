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
    assert(node == &list.head);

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
