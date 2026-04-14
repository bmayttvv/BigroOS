#include "vmm.h"
#include "pmm.h"
#include "utils/string_utils.h"

uint32_t* page_directory;

static inline void load_page_directory(uint32_t* pd) {
    asm volatile("mov %0, %%cr3" : : "r"(pd));
}

static inline void enable_paging() {
    uint32_t cr0;
    asm volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000;
    asm volatile("mov %0, %%cr0" : : "r"(cr0));
}

void vmm_init() {
    page_directory = (uint32_t*)pmm_alloc_block();
    memset(page_directory, 0, PAGE_SIZE);

    // Identity map the first 4MB so VGA and kernel continue to work without faulting immediately.
    uint32_t* first_page_table = (uint32_t*)pmm_alloc_block();
    memset(first_page_table, 0, PAGE_SIZE);

    for (int i = 0; i < PAGES_PER_TABLE; i++) {
        first_page_table[i] = (i * PAGE_SIZE) | PTE_PRESENT | PTE_RW;
    }

    page_directory[0] = ((uint32_t)first_page_table) | PTE_PRESENT | PTE_RW;

    load_page_directory(page_directory);
    enable_paging();
}

void vmm_map_page(uint32_t phys, uint32_t virt) {
    uint32_t pdindex = virt >> 22;
    uint32_t ptindex = virt >> 12 & 0x03FF;

    if (!(page_directory[pdindex] & PTE_PRESENT)) {
        uint32_t* new_table = (uint32_t*)pmm_alloc_block();
        memset(new_table, 0, PAGE_SIZE);
        page_directory[pdindex] = ((uint32_t)new_table) | PTE_PRESENT | PTE_RW;
    }

    uint32_t* table = (uint32_t*)(page_directory[pdindex] & ~0xFFF);
    table[ptindex] = (phys & ~0xFFF) | PTE_PRESENT | PTE_RW;
}
