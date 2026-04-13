#ifndef VMM_H
#define VMM_H

#include <stdint.h>
#include <stddef.h>

#define PAGES_PER_TABLE 1024
#define PAGES_PER_DIR   1024
#define PAGE_SIZE       4096

// PDE/PTE flags
#define PTE_PRESENT  1
#define PTE_RW       2

void vmm_init();
void vmm_map_page(uint32_t phys, uint32_t virt);

#endif
