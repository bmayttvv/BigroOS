#ifndef PMM_H
#define PMM_H

#include <stdint.h>
#include <stddef.h>

#define PMM_BLOCK_SIZE 4096
#define PMM_BLOCKS_PER_BYTE 8

void pmm_init(uint32_t mem_size, uint32_t bitmap_addr);
void pmm_init_region(uint32_t start, uint32_t size);
void pmm_deinit_region(uint32_t start, uint32_t size);
void* pmm_alloc_block();
void pmm_free_block(void* p);
uint32_t pmm_get_free_block_count();
uint32_t pmm_get_total_block_count();

#endif
