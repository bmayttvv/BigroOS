#include "pmm.h"
#include "utils/string_utils.h"

static uint32_t* pmm_bitmap;
static uint32_t pmm_max_blocks;
static uint32_t pmm_used_blocks;

static inline void bitmap_set(uint32_t bit) {
    pmm_bitmap[bit / 32] |= (1 << (bit % 32));
}

static inline void bitmap_unset(uint32_t bit) {
    pmm_bitmap[bit / 32] &= ~(1 << (bit % 32));
}

static inline int bitmap_test(uint32_t bit) {
    return pmm_bitmap[bit / 32] & (1 << (bit % 32));
}

static int pmm_find_first_free() {
    for (uint32_t i = 0; i < pmm_max_blocks / 32; i++) {
        if (pmm_bitmap[i] != 0xFFFFFFFF) {
            for (int j = 0; j < 32; j++) {
                int bit = 1 << j;
                if (!(pmm_bitmap[i] & bit)) {
                    return i * 32 + j;
                }
            }
        }
    }
    return -1;
}

void pmm_init(uint32_t mem_size, uint32_t bitmap_addr) {
    pmm_max_blocks = mem_size / PMM_BLOCK_SIZE;
    pmm_used_blocks = pmm_max_blocks; // Initially all used/unmapped
    pmm_bitmap = (uint32_t*)bitmap_addr;
    
    // Set all memory as used initially
    memset(pmm_bitmap, 0xFF, pmm_max_blocks / PMM_BLOCKS_PER_BYTE);
}

void pmm_init_region(uint32_t start, uint32_t size) {
    int align = start / PMM_BLOCK_SIZE;
    int blocks = size / PMM_BLOCK_SIZE;
    if (size % PMM_BLOCK_SIZE) blocks++;

    for (int i = 0; i < blocks; i++) {
        bitmap_unset(align + i);
        pmm_used_blocks--;
    }
}

void pmm_deinit_region(uint32_t start, uint32_t size) {
    int align = start / PMM_BLOCK_SIZE;
    int blocks = size / PMM_BLOCK_SIZE;
    if (size % PMM_BLOCK_SIZE) blocks++;

    for (int i = 0; i < blocks; i++) {
        bitmap_set(align + i);
        pmm_used_blocks++;
    }
}

void* pmm_alloc_block() {
    if (pmm_max_blocks - pmm_used_blocks <= 0) {
        return NULL; // Out of memory
    }

    int frame = pmm_find_first_free();
    if (frame == -1) {
        return NULL;
    }

    bitmap_set(frame);
    pmm_used_blocks++;
    return (void*)(frame * PMM_BLOCK_SIZE);
}

void pmm_free_block(void* p) {
    uint32_t addr = (uint32_t)p;
    int frame = addr / PMM_BLOCK_SIZE;

    if (bitmap_test(frame)) {
        bitmap_unset(frame);
        pmm_used_blocks--;
    }
}

uint32_t pmm_get_free_block_count() {
    return pmm_max_blocks - pmm_used_blocks;
}

uint32_t pmm_get_total_block_count() {
    return pmm_max_blocks;
}
