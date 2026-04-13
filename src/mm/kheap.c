#include "kheap.h"
#include "vmm.h"
#include "pmm.h"

#define KHEAP_START 0xC0000000

typedef struct header {
    size_t size;
    struct header* next;
    uint8_t is_free;
} header_t;

static header_t* head = NULL;
static uint32_t heap_end = KHEAP_START;

void kheap_init() {
    uint32_t phys = (uint32_t)pmm_alloc_block();
    vmm_map_page(phys, heap_end);
    
    head = (header_t*)heap_end;
    head->size = PAGE_SIZE - sizeof(header_t);
    head->next = NULL;
    head->is_free = 1;

    heap_end += PAGE_SIZE;
}

static void expand_heap(size_t size) {
    uint32_t needed_pages = (size + sizeof(header_t)) / PAGE_SIZE + 1;
    
    for (uint32_t i = 0; i < needed_pages; i++) {
        uint32_t phys = (uint32_t)pmm_alloc_block();
        if (!phys) return;
        vmm_map_page(phys, heap_end);
        heap_end += PAGE_SIZE;
    }
    
    // Find the last block
    header_t* curr = head;
    while (curr->next) {
        curr = curr->next;
    }
    
    header_t* new_block = (header_t*)((uint32_t)curr + sizeof(header_t) + curr->size);
    new_block->size = (needed_pages * PAGE_SIZE) - sizeof(header_t);
    new_block->is_free = 1;
    new_block->next = NULL;
    
    curr->next = new_block;
}

void* kmalloc(size_t size) {
    if (size == 0) return NULL;
    
    header_t* curr = head;
    while (curr) {
        if (curr->is_free && curr->size >= size) {
            if (curr->size > size + sizeof(header_t) + 16) {
                header_t* new_block = (header_t*)((uint32_t)curr + sizeof(header_t) + size);
                new_block->size = curr->size - size - sizeof(header_t);
                new_block->is_free = 1;
                new_block->next = curr->next;
                
                curr->next = new_block;
                curr->size = size;
            }
            curr->is_free = 0;
            return (void*)((uint32_t)curr + sizeof(header_t));
        }
        curr = curr->next;
    }
    
    expand_heap(size);
    
    curr = head;
    while (curr) {
        if (curr->is_free && curr->size >= size) {
            if (curr->size > size + sizeof(header_t) + 16) {
                header_t* new_block = (header_t*)((uint32_t)curr + sizeof(header_t) + size);
                new_block->size = curr->size - size - sizeof(header_t);
                new_block->is_free = 1;
                new_block->next = curr->next;
                
                curr->next = new_block;
                curr->size = size;
            }
            curr->is_free = 0;
            return (void*)((uint32_t)curr + sizeof(header_t));
        }
        curr = curr->next;
    }
    
    return NULL;
}

void kfree(void* ptr) {
    if (!ptr) return;
    
    header_t* block = (header_t*)((uint32_t)ptr - sizeof(header_t));
    block->is_free = 1;
    
    // Merge adjacent free blocks
    header_t* curr = head;
    while (curr && curr->next) {
        if (curr->is_free && curr->next->is_free) {
            curr->size += curr->next->size + sizeof(header_t);
            curr->next = curr->next->next;
        } else {
            curr = curr->next;
        }
    }
}
