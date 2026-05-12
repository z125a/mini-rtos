#include "rtos_mem.h"
#include "rtos_port.h"
#include <string.h>

/* Block header for first-fit allocator */
typedef struct mem_block {
    struct mem_block *next;
    size_t            size;   /* Size of usable area (excluding header) */
    bool              free;
} mem_block_t;

#define BLOCK_HDR_SIZE  (sizeof(mem_block_t))
#define ALIGN_SIZE      8
#define ALIGN_UP(x)     (((x) + ALIGN_SIZE - 1) & ~(ALIGN_SIZE - 1))

static uint8_t heap[RTOS_HEAP_SIZE] __attribute__((aligned(ALIGN_SIZE)));
static mem_block_t *free_list = NULL;
static size_t free_bytes = 0;
static size_t min_free_bytes = 0;

void rtos_mem_init(void)
{
    free_list = (mem_block_t *)heap;
    free_list->next = NULL;
    free_list->size = RTOS_HEAP_SIZE - BLOCK_HDR_SIZE;
    free_list->free = true;
    free_bytes = free_list->size;
    min_free_bytes = free_bytes;
}

void *rtos_malloc(size_t size)
{
    if (size == 0) return NULL;

    size = ALIGN_UP(size);

    rtos_port_enter_critical();

    mem_block_t *block = free_list;
    while (block) {
        if (block->free && block->size >= size) {
            /* Split block if remaining space is large enough */
            if (block->size >= size + BLOCK_HDR_SIZE + ALIGN_SIZE) {
                mem_block_t *new_block = (mem_block_t *)((uint8_t *)block +
                                          BLOCK_HDR_SIZE + size);
                new_block->next = block->next;
                new_block->size = block->size - size - BLOCK_HDR_SIZE;
                new_block->free = true;
                block->next = new_block;
                block->size = size;
            }
            block->free = false;
            free_bytes -= block->size;
            if (free_bytes < min_free_bytes) {
                min_free_bytes = free_bytes;
            }
            rtos_port_exit_critical();
            return (void *)((uint8_t *)block + BLOCK_HDR_SIZE);
        }
        block = block->next;
    }

    rtos_port_exit_critical();
    return NULL;
}

void rtos_free(void *ptr)
{
    if (!ptr) return;

    mem_block_t *block = (mem_block_t *)((uint8_t *)ptr - BLOCK_HDR_SIZE);

    rtos_port_enter_critical();

    block->free = true;
    free_bytes += block->size;

    /* Coalesce with next block if free */
    if (block->next && block->next->free) {
        block->size += BLOCK_HDR_SIZE + block->next->size;
        block->next = block->next->next;
    }

    /* Coalesce with previous block if free */
    mem_block_t *prev = free_list;
    if (prev != block) {
        while (prev && prev->next != block) {
            prev = prev->next;
        }
        if (prev && prev->free) {
            prev->size += BLOCK_HDR_SIZE + block->size;
            prev->next = block->next;
        }
    }

    rtos_port_exit_critical();
}

size_t rtos_mem_get_free(void)
{
    return free_bytes;
}

size_t rtos_mem_get_min_free(void)
{
    return min_free_bytes;
}
