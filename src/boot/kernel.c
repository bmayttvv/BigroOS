#include "vga.h"
#include "keyboard.h"
#include "utils/util.h"
#include "utils/idt.h"
#include "utils/isr.h"
#include "utils/irq.h"
#include "utils/timer.h"
#include "utils/util.h"
#include "shell/shell.h"
#include "fs/ext2/ext2.h"
#include "multiboot.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/kheap.h"

#define FPS 30

void kernel_main(uint32_t magic, multiboot_info_t* mbi) {
    idt_init();
    isr_init();
    irq_init();
    terminal_initialize();
    timer_init();
    keyboard_init();
    
    if (magic != MULTIBOOT_BOOTLOADER_MAGIC) {
        terminal_writestring("Invalid multiboot magic number!\n");
        return;
    }

    uint32_t mem_size = (mbi->mem_upper * 1024) + 0x100000;
    pmm_init(mem_size, 0x200000); 
    pmm_init_region(0x0, 0x400000); // Reserve 0-4MB for kernel, bios, VGA, struct, etc.

    vmm_init();
    kheap_init();
    
    void* test_ptr = kmalloc(128);
    if (test_ptr) {
        terminal_writestring("Memory Management initialized successfully!\n");
        kfree(test_ptr);
    }

    // Initialize filesystem
    ext2_init();
    
    shell_initialize();
    
    unsigned int last_frame = 0, last = 0;  // Removed unused last_key_press
    char LastKeys[128] = { 0 };

    while(true) {
        size_t x, y;  // Changed from unsigned int to size_t
        terminal_getcursorposition(&x, &y);
        const unsigned int now = (unsigned int) timer_get();

        if (now != last) {
            last = now;
        }

		if ((now - last_frame) > (TIMER_TPS / FPS)) {
            last_frame = now;

			// Check if the last key pressed was released
			bool Keys[128] = { 0 };
			
			for (int i = 0; i < 128; i++) {
				if (keyboard.chars[i]) {
					Keys[i] = true;
				}else if (keyboard.releasedchars[i]) {
					Keys[i] = false;
				}
			}

			for (int i = 0; i < 128; i++) {
				if (LastKeys[i] != Keys[i]) {
					if (Keys[i]) {
						if (i == 0) continue;

						if ((char) i == KEY_BACKSPACE) {
							user_input('\b');
						}else if ((char) i == KEY_ENTER) {
							user_input('\n');
						}else {
							bool Shift = keyboard.mods & KEY_MOD_SHIFT;
							char c = (char) i;

							if (Shift)
								c = shift_char(c);
							
							user_input(c);
						}
					}
				}

				LastKeys[i] = Keys[i];
			}
		}
		
	}
}