#ifndef FB_H
#define FB_H

#include <stdbool.h>
#include <stdint.h>
#include "boot/multiboot.h"

void fb_init(multiboot_info_t* mbi);
void fb_putpixel(int x, int y, uint32_t color);
void fb_clear(uint32_t color);
bool fb_is_ready(void);
void fb_fill_rect(int x, int y, int w, int h, uint32_t color);
void fb_draw_char(int x, int y, char c, uint32_t fg, uint32_t bg);
void fb_draw_text(int x, int y, const char* text, uint32_t fg, uint32_t bg);

#endif