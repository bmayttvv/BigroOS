#include "utils/keyboard.h"
#include "utils/util.h"
#include "utils/idt.h"
#include "utils/isr.h"
#include "utils/irq.h"
#include "utils/timer.h"
#include "shell/shell.h"
#include "fs/ext2/ext2.h"
#include "boot/multiboot.h"
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "mm/kheap.h"
#include "utils/fb.h"

#define FPS 30
#define MULTIBOOT_INFO_FRAMEBUFFER (1 << 12)

static int fb_debug_x = 16;
static int fb_debug_y = 40;
static uint32_t fb_debug_fg = 0x00FFFFFF;
static uint32_t fb_debug_bg = 0x00202020;

static void kernel_debug_write(const char* msg);

static void map_framebuffer_identity(multiboot_info_t* mbi) {
    if (!(mbi->flags & MULTIBOOT_INFO_FRAMEBUFFER) || !fb_is_ready()) {
        return;
    }

    uint64_t fb_addr64 = mbi->framebuffer_addr;
    if (fb_addr64 > 0xFFFFFFFFull) {
        kernel_debug_write("Framebuffer address above 4GB; cannot map\n");
        return;
    }

    uint32_t fb_addr = (uint32_t)fb_addr64;
    uint32_t fb_size = mbi->framebuffer_pitch * mbi->framebuffer_height;
    if (fb_size == 0) {
        return;
    }

    uint32_t start = fb_addr & ~(PAGE_SIZE - 1);
    uint32_t end = (fb_addr + fb_size + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);

    for (uint32_t page = start; page < end; page += PAGE_SIZE) {
        vmm_map_page(page, page);
    }
}

static void kernel_debug_write(const char* msg) {
    fb_draw_text(fb_debug_x, fb_debug_y, msg, fb_debug_fg, fb_debug_bg);

    int lines = 1;
    for (const char* p = msg; *p != '\0'; p++) {
        if (*p == '\n') {
            lines++;
        }
    }

    fb_debug_y += lines * 8;
}

void kernel_main(uint32_t magic, multiboot_info_t* mbi) {
    idt_init();
    isr_init();
    irq_init();
    // terminal_initialize();
    timer_init();
    keyboard_init();

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC) {
        kernel_debug_write("Invalid multiboot magic number!\n");
        return;
    }

    // Framebuffer setup is optional; VGA text mode remains the fallback.
    if (mbi->flags & MULTIBOOT_INFO_FRAMEBUFFER) {
        fb_init(mbi);

        if (fb_is_ready()) {
            fb_clear(0x00202020);
            fb_fill_rect(150, 100, 300, 200, 0x00FF0000);
            fb_draw_text(16, 16, "Framebuffer mode active", 0x00FFFFFF, 0x00202020);
            fb_draw_text(16, 28, "BigroOS text rendering demo", 0x00A0FF70, 0x00202020);

            kernel_debug_write("Framebuffer detected!\n");
        } else {
            kernel_debug_write("Framebuffer init failed (unsupported mode)\n");
        }

    } else {
        kernel_debug_write("No framebuffer :(\n");
    }

    // ===== Memory =====
    uint32_t mem_size = (mbi->mem_upper * 1024) + 0x100000;
    pmm_init(mem_size, 0x200000);
    pmm_init_region(0x0, 0x400000);

    vmm_init();
    map_framebuffer_identity(mbi);
    kheap_init();

    void* test_ptr = kmalloc(128);
    if (test_ptr) {
        kernel_debug_write("Memory Management initialized successfully!\n");
        kfree(test_ptr);
    } else {
        kernel_debug_write("fail");
    }

    // ===== Filesystem =====
    kernel_debug_write("Initializing EXT2...\n");
    ext2_init();
    kernel_debug_write("EXT2 init complete\n");

    // ===== Shell =====
    // shell_initialize();

    // ===== Input loop =====
    unsigned int last_frame = 0;
    unsigned int last_tick = 0;
    char last_keys[128] = { 0 };

    while (true) {
        const unsigned int now = (unsigned int) timer_get();

        if (now != last_tick) {
            last_tick = now;
        }

        if ((now - last_frame) > (TIMER_TPS / FPS)) {
            last_frame = now;

            bool keys[128] = { 0 };

            for (int i = 0; i < 128; i++) {
                if (keyboard.chars[i]) {
                    keys[i] = true;
                } else if (keyboard.releasedchars[i]) {
                    keys[i] = false;
                }
            }

            for (int i = 0; i < 128; i++) {
                if (last_keys[i] != keys[i]) {
                    if (keys[i]) {
                        if (i == 0) continue;

                        if ((char)i == KEY_BACKSPACE) {
                            user_input('\b');
                        } else if ((char)i == KEY_ENTER) {
                            user_input('\n');
                        } else {
                            bool Shift = keyboard.mods & KEY_MOD_SHIFT;
                            char c = (char)i;

                            if (Shift)
                                c = shift_char(c);

                            user_input(c);
                        }
                    }
                }

                last_keys[i] = keys[i];
            }
        }
    }
}