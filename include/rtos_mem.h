#ifndef RTOS_MEM_H
#define RTOS_MEM_H

#include "rtos_types.h"

/* Initialize the memory allocator */
void rtos_mem_init(void);

/* Allocate memory from the RTOS heap */
void *rtos_malloc(size_t size);

/* Free previously allocated memory */
void rtos_free(void *ptr);

/* Get free heap size */
size_t rtos_mem_get_free(void);

/* Get minimum ever free heap size (watermark) */
size_t rtos_mem_get_min_free(void);

#endif /* RTOS_MEM_H */
