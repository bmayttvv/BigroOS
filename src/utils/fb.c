#include "fb.h"
#include "boot/multiboot.h"

static uint8_t* fb;
static uint32_t width;
static uint32_t height;
static uint32_t pitch;
static uint8_t bpp;
static uint8_t bytes_per_pixel;
static uint8_t fb_type;
static uint8_t red_pos;
static uint8_t red_size;
static uint8_t green_pos;
static uint8_t green_size;
static uint8_t blue_pos;
static uint8_t blue_size;
static bool ready;

#define FB_FONT_WIDTH 5
#define FB_FONT_HEIGHT 7
#define FB_CHAR_ADVANCE_X 6
#define FB_CHAR_ADVANCE_Y 8

static inline uint32_t scale_to_mask(uint8_t value, uint8_t bits) {
    if (bits == 0) {
        return 0;
    }

    uint32_t max_in = 255;
    uint32_t max_out = (1u << bits) - 1u;
    return (value * max_out + (max_in / 2)) / max_in;
}

static uint8_t fb_indexed_color(uint32_t color) {
    static const uint8_t palette16[16][3] = {
        {0x00, 0x00, 0x00}, {0x00, 0x00, 0xAA}, {0x00, 0xAA, 0x00}, {0x00, 0xAA, 0xAA},
        {0xAA, 0x00, 0x00}, {0xAA, 0x00, 0xAA}, {0xAA, 0x55, 0x00}, {0xAA, 0xAA, 0xAA},
        {0x55, 0x55, 0x55}, {0x55, 0x55, 0xFF}, {0x55, 0xFF, 0x55}, {0x55, 0xFF, 0xFF},
        {0xFF, 0x55, 0x55}, {0xFF, 0x55, 0xFF}, {0xFF, 0xFF, 0x55}, {0xFF, 0xFF, 0xFF}
    };

    uint8_t r = (uint8_t)((color >> 16) & 0xFF);
    uint8_t g = (uint8_t)((color >> 8) & 0xFF);
    uint8_t b = (uint8_t)(color & 0xFF);

    uint32_t best_dist = 0xFFFFFFFFu;
    uint8_t best_index = 0;

    for (uint8_t i = 0; i < 16; i++) {
        int dr = (int)r - (int)palette16[i][0];
        int dg = (int)g - (int)palette16[i][1];
        int db = (int)b - (int)palette16[i][2];
        uint32_t dist = (uint32_t)(dr * dr + dg * dg + db * db);

        if (dist < best_dist) {
            best_dist = dist;
            best_index = i;
        }
    }

    return best_index;
}

static char fb_ascii_upper(char c) {
    if (c >= 'a' && c <= 'z') {
        return (char)(c - ('a' - 'A'));
    }
    return c;
}

static void fb_get_glyph_rows(char c, uint8_t rows[FB_FONT_HEIGHT]) {
    c = fb_ascii_upper(c);

    for (int i = 0; i < FB_FONT_HEIGHT; i++) {
        rows[i] = 0;
    }

    switch (c) {
        case 'A': rows[0]=0x04; rows[1]=0x0A; rows[2]=0x11; rows[3]=0x1F; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
        case 'B': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1E; rows[4]=0x11; rows[5]=0x11; rows[6]=0x1E; break;
        case 'C': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x10; rows[3]=0x10; rows[4]=0x10; rows[5]=0x11; rows[6]=0x0E; break;
        case 'D': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x11; rows[6]=0x1E; break;
        case 'E': rows[0]=0x1F; rows[1]=0x10; rows[2]=0x10; rows[3]=0x1E; rows[4]=0x10; rows[5]=0x10; rows[6]=0x1F; break;
        case 'F': rows[0]=0x1F; rows[1]=0x10; rows[2]=0x10; rows[3]=0x1E; rows[4]=0x10; rows[5]=0x10; rows[6]=0x10; break;
        case 'G': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x10; rows[3]=0x17; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
        case 'H': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1F; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
        case 'I': rows[0]=0x1F; rows[1]=0x04; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x1F; break;
        case 'J': rows[0]=0x1F; rows[1]=0x01; rows[2]=0x01; rows[3]=0x01; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
        case 'K': rows[0]=0x11; rows[1]=0x12; rows[2]=0x14; rows[3]=0x18; rows[4]=0x14; rows[5]=0x12; rows[6]=0x11; break;
        case 'L': rows[0]=0x10; rows[1]=0x10; rows[2]=0x10; rows[3]=0x10; rows[4]=0x10; rows[5]=0x10; rows[6]=0x1F; break;
        case 'M': rows[0]=0x11; rows[1]=0x1B; rows[2]=0x15; rows[3]=0x15; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
        case 'N': rows[0]=0x11; rows[1]=0x19; rows[2]=0x15; rows[3]=0x13; rows[4]=0x11; rows[5]=0x11; rows[6]=0x11; break;
        case 'O': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
        case 'P': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1E; rows[4]=0x10; rows[5]=0x10; rows[6]=0x10; break;
        case 'Q': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x15; rows[5]=0x12; rows[6]=0x0D; break;
        case 'R': rows[0]=0x1E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x1E; rows[4]=0x14; rows[5]=0x12; rows[6]=0x11; break;
        case 'S': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x10; rows[3]=0x0E; rows[4]=0x01; rows[5]=0x11; rows[6]=0x0E; break;
        case 'T': rows[0]=0x1F; rows[1]=0x04; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x04; break;
        case 'U': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
        case 'V': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x11; rows[4]=0x11; rows[5]=0x0A; rows[6]=0x04; break;
        case 'W': rows[0]=0x11; rows[1]=0x11; rows[2]=0x11; rows[3]=0x15; rows[4]=0x15; rows[5]=0x15; rows[6]=0x0A; break;
        case 'X': rows[0]=0x11; rows[1]=0x11; rows[2]=0x0A; rows[3]=0x04; rows[4]=0x0A; rows[5]=0x11; rows[6]=0x11; break;
        case 'Y': rows[0]=0x11; rows[1]=0x11; rows[2]=0x0A; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x04; break;
        case 'Z': rows[0]=0x1F; rows[1]=0x01; rows[2]=0x02; rows[3]=0x04; rows[4]=0x08; rows[5]=0x10; rows[6]=0x1F; break;

        case '0': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x13; rows[3]=0x15; rows[4]=0x19; rows[5]=0x11; rows[6]=0x0E; break;
        case '1': rows[0]=0x04; rows[1]=0x0C; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x04; rows[6]=0x0E; break;
        case '2': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x01; rows[3]=0x02; rows[4]=0x04; rows[5]=0x08; rows[6]=0x1F; break;
        case '3': rows[0]=0x1E; rows[1]=0x01; rows[2]=0x01; rows[3]=0x0E; rows[4]=0x01; rows[5]=0x01; rows[6]=0x1E; break;
        case '4': rows[0]=0x02; rows[1]=0x06; rows[2]=0x0A; rows[3]=0x12; rows[4]=0x1F; rows[5]=0x02; rows[6]=0x02; break;
        case '5': rows[0]=0x1F; rows[1]=0x10; rows[2]=0x10; rows[3]=0x1E; rows[4]=0x01; rows[5]=0x01; rows[6]=0x1E; break;
        case '6': rows[0]=0x0E; rows[1]=0x10; rows[2]=0x10; rows[3]=0x1E; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
        case '7': rows[0]=0x1F; rows[1]=0x01; rows[2]=0x02; rows[3]=0x04; rows[4]=0x08; rows[5]=0x08; rows[6]=0x08; break;
        case '8': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x0E; rows[4]=0x11; rows[5]=0x11; rows[6]=0x0E; break;
        case '9': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x11; rows[3]=0x0F; rows[4]=0x01; rows[5]=0x01; rows[6]=0x0E; break;

        case ' ': break;
        case '.': rows[6]=0x04; break;
        case ',': rows[5]=0x04; rows[6]=0x08; break;
        case ':': rows[2]=0x04; rows[5]=0x04; break;
        case ';': rows[2]=0x04; rows[5]=0x04; rows[6]=0x08; break;
        case '!': rows[0]=0x04; rows[1]=0x04; rows[2]=0x04; rows[3]=0x04; rows[5]=0x04; break;
        case '?': rows[0]=0x0E; rows[1]=0x11; rows[2]=0x01; rows[3]=0x02; rows[5]=0x04; break;
        case '-': rows[3]=0x0E; break;
        case '_': rows[6]=0x1F; break;
        case '+': rows[2]=0x04; rows[3]=0x0E; rows[4]=0x04; break;
        case '/': rows[0]=0x01; rows[1]=0x02; rows[2]=0x04; rows[3]=0x08; rows[4]=0x10; break;
        case '\\': rows[0]=0x10; rows[1]=0x08; rows[2]=0x04; rows[3]=0x02; rows[4]=0x01; break;
        case '(': rows[1]=0x02; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x02; break;
        case ')': rows[1]=0x08; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x08; break;
        case '[': rows[1]=0x06; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x06; break;
        case ']': rows[1]=0x0C; rows[2]=0x04; rows[3]=0x04; rows[4]=0x04; rows[5]=0x0C; break;
        case '=': rows[2]=0x0E; rows[4]=0x0E; break;

        default:
            rows[0]=0x1F; rows[1]=0x11; rows[2]=0x15; rows[3]=0x15; rows[4]=0x15; rows[5]=0x11; rows[6]=0x1F;
            break;
    }
}

static inline uint32_t fb_pack_color(uint32_t color) {
    uint8_t r = (uint8_t)((color >> 16) & 0xFF);
    uint8_t g = (uint8_t)((color >> 8) & 0xFF);
    uint8_t b = (uint8_t)(color & 0xFF);

    if (fb_type == 0) {
        return fb_indexed_color(color);
    }

    if (fb_type == 1 && red_size != 0 && green_size != 0 && blue_size != 0) {
        uint32_t pr = scale_to_mask(r, red_size) << red_pos;
        uint32_t pg = scale_to_mask(g, green_size) << green_pos;
        uint32_t pb = scale_to_mask(b, blue_size) << blue_pos;
        return pr | pg | pb;
    }

    if (bpp == 15) {
        return ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
    }

    if (bpp == 16) {
        return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
    }

    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

void fb_init(multiboot_info_t* mbi) {
    fb = (uint8_t*)(uint64_t)mbi->framebuffer_addr;
    width = mbi->framebuffer_width;
    height = mbi->framebuffer_height;
    pitch = mbi->framebuffer_pitch;
    bpp = mbi->framebuffer_bpp;
    fb_type = mbi->framebuffer_type;
    red_pos = mbi->framebuffer_red_field_position;
    red_size = mbi->framebuffer_red_mask_size;
    green_pos = mbi->framebuffer_green_field_position;
    green_size = mbi->framebuffer_green_mask_size;
    blue_pos = mbi->framebuffer_blue_field_position;
    blue_size = mbi->framebuffer_blue_mask_size;

    bytes_per_pixel = (uint8_t)((bpp + 7) / 8);

    bool rgb_ok = (fb_type == 1) && (bytes_per_pixel == 2 || bytes_per_pixel == 3 || bytes_per_pixel == 4);
    bool indexed_ok = (fb_type == 0) && (bytes_per_pixel == 1);

    ready = (fb != 0) && (width != 0) && (height != 0) && (pitch != 0) && (rgb_ok || indexed_ok);
}

void fb_putpixel(int x, int y, uint32_t color) {
    if (!ready) {
        return;
    }

    if (x < 0 || y < 0 || (uint32_t)x >= width || (uint32_t)y >= height) {
        return;
    }

    uint8_t* pixel = fb + (uint32_t)y * pitch + (uint32_t)x * bytes_per_pixel;
    uint32_t packed = fb_pack_color(color);

    if (bytes_per_pixel == 1) {
        pixel[0] = (uint8_t)(packed & 0xFF);
    } else if (bytes_per_pixel == 2) {
        pixel[0] = (uint8_t)(packed & 0xFF);
        pixel[1] = (uint8_t)((packed >> 8) & 0xFF);
    } else if (bytes_per_pixel == 3) {
        pixel[0] = (uint8_t)(packed & 0xFF);
        pixel[1] = (uint8_t)((packed >> 8) & 0xFF);
        pixel[2] = (uint8_t)((packed >> 16) & 0xFF);
    } else {
        pixel[0] = (uint8_t)(packed & 0xFF);
        pixel[1] = (uint8_t)((packed >> 8) & 0xFF);
        pixel[2] = (uint8_t)((packed >> 16) & 0xFF);
        pixel[3] = 0;
    }
}

void fb_clear(uint32_t color) {
    if (!ready) {
        return;
    }

    for (uint32_t y = 0; y < height; y++) {
        for (uint32_t x = 0; x < width; x++) {
            fb_putpixel((int)x, (int)y, color);
        }
    }
}

bool fb_is_ready(void) {
    return ready;
}

void fb_fill_rect(int x, int y, int w, int h, uint32_t color) {
    if (!ready || w <= 0 || h <= 0) {
        return;
    }

    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            fb_putpixel(xx, yy, color);
        }
    }
}

void fb_draw_char(int x, int y, char c, uint32_t fg, uint32_t bg) {
    if (!ready) {
        return;
    }

    uint8_t rows[FB_FONT_HEIGHT];
    fb_get_glyph_rows(c, rows);

    for (int yy = 0; yy < FB_CHAR_ADVANCE_Y; yy++) {
        for (int xx = 0; xx < FB_CHAR_ADVANCE_X; xx++) {
            bool is_glyph_pixel = false;

            if (yy < FB_FONT_HEIGHT && xx < FB_FONT_WIDTH) {
                is_glyph_pixel = ((rows[yy] >> (FB_FONT_WIDTH - 1 - xx)) & 1u) != 0;
            }

            fb_putpixel(x + xx, y + yy, is_glyph_pixel ? fg : bg);
        }
    }
}

void fb_draw_text(int x, int y, const char* text, uint32_t fg, uint32_t bg) {
    if (!ready || text == 0) {
        return;
    }

    int cx = x;
    int cy = y;

    for (const char* p = text; *p != '\0'; p++) {
        char ch = *p;

        if (ch == '\n') {
            cx = x;
            cy += FB_CHAR_ADVANCE_Y;
            continue;
        }

        if (ch == '\t') {
            cx += FB_CHAR_ADVANCE_X * 4;
            continue;
        }

        if (cx + FB_FONT_WIDTH >= (int)width) {
            cx = x;
            cy += FB_CHAR_ADVANCE_Y;
        }

        if (cy + FB_FONT_HEIGHT >= (int)height) {
            break;
        }

        fb_draw_char(cx, cy, ch, fg, bg);
        cx += FB_CHAR_ADVANCE_X;
    }
}