#include "edit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fs/ext2/ext2.h"
#include "utils/keyboard.h"
#include "utils/string_utils.h"
#include "utils/vga.h"

#define EDITOR_MAX_BUFFER 8192
#define EDITOR_TEXT_ROWS (VGA_HEIGHT - 2)
#define EDITOR_STATUS_LEN 96

static char editor_buffer[EDITOR_MAX_BUFFER];
static size_t editor_length;
static size_t editor_cursor;
static size_t editor_row_offset;
static bool editor_dirty;
static char editor_filename[128];
static char editor_status[EDITOR_STATUS_LEN];

static void set_status(const char* message)
{
    size_t i = 0;
    while (message[i] != '\0' && i < EDITOR_STATUS_LEN - 1)
    {
        editor_status[i] = message[i];
        i++;
    }
    editor_status[i] = '\0';
}

static void copy_filename(const char* filename)
{
    size_t i = 0;
    while (filename[i] != '\0' && i < sizeof(editor_filename) - 1)
    {
        editor_filename[i] = filename[i];
        i++;
    }
    editor_filename[i] = '\0';
}

static size_t line_start(size_t index)
{
    while (index > 0 && editor_buffer[index - 1] != '\n')
    {
        index--;
    }
    return index;
}

static size_t line_end(size_t index)
{
    while (index < editor_length && editor_buffer[index] != '\n')
    {
        index++;
    }
    return index;
}

static void get_cursor_doc_pos(size_t* row, size_t* col)
{
    *row = 0;
    *col = 0;
    for (size_t i = 0; i < editor_cursor; i++)
    {
        if (editor_buffer[i] == '\n')
        {
            (*row)++;
            *col = 0;
        }
        else
        {
            (*col)++;
        }
    }
}

static void insert_char(char c)
{
    if (editor_length >= EDITOR_MAX_BUFFER - 1)
    {
        set_status("Buffer full");
        return;
    }

    for (size_t i = editor_length; i > editor_cursor; i--)
    {
        editor_buffer[i] = editor_buffer[i - 1];
    }
    editor_buffer[editor_cursor] = c;
    editor_cursor++;
    editor_length++;
    editor_buffer[editor_length] = '\0';
    editor_dirty = true;
}

static void delete_char_before_cursor(void)
{
    if (editor_cursor == 0 || editor_length == 0)
    {
        return;
    }

    size_t delete_pos = editor_cursor - 1;
    for (size_t i = delete_pos; i < editor_length; i++)
    {
        editor_buffer[i] = editor_buffer[i + 1];
    }
    editor_cursor--;
    editor_length--;
    editor_dirty = true;
}

static void delete_char_at_cursor(void)
{
    if (editor_cursor >= editor_length)
    {
        return;
    }

    for (size_t i = editor_cursor; i < editor_length; i++)
    {
        editor_buffer[i] = editor_buffer[i + 1];
    }
    editor_length--;
    editor_dirty = true;
}

static void move_cursor_left(void)
{
    if (editor_cursor > 0)
    {
        editor_cursor--;
    }
}

static void move_cursor_right(void)
{
    if (editor_cursor < editor_length)
    {
        editor_cursor++;
    }
}

static void move_cursor_up(void)
{
    size_t current_start = line_start(editor_cursor);
    if (current_start == 0)
    {
        return;
    }

    size_t col = editor_cursor - current_start;
    size_t prev_end = current_start - 1;
    size_t prev_start = line_start(prev_end);
    size_t prev_len = prev_end - prev_start;

    editor_cursor = prev_start + (col < prev_len ? col : prev_len);
}

static void move_cursor_down(void)
{
    size_t current_start = line_start(editor_cursor);
    size_t current_col = editor_cursor - current_start;
    size_t current_end = line_end(editor_cursor);

    if (current_end >= editor_length)
    {
        return;
    }

    size_t next_start = current_end + 1;
    size_t next_end = line_end(next_start);
    size_t next_len = next_end - next_start;

    editor_cursor = next_start + (current_col < next_len ? current_col : next_len);
}

static void save_file(void)
{
    if (ext2_write_file(editor_filename, editor_buffer, (uint32_t)editor_length) == 0)
    {
        editor_dirty = false;
        set_status("Saved");
    }
    else
    {
        set_status("Save failed");
    }
}

static void draw_text_rows(void)
{
    size_t doc_row = 0;
    size_t doc_col = 0;

    for (size_t i = 0; i < editor_length; i++)
    {
        char c = editor_buffer[i];
        if (doc_row >= editor_row_offset && doc_row < editor_row_offset + EDITOR_TEXT_ROWS)
        {
            size_t screen_y = 1 + (doc_row - editor_row_offset);
            if (c != '\n' && doc_col < VGA_WIDTH)
            {
                terminal_putentryat(c, vga_entry_color(VGA_COLOR_WHITE, VGA_COLOR_DARK_GREY),
                                    doc_col, screen_y);
            }
        }

        if (c == '\n')
        {
            doc_row++;
            doc_col = 0;
        }
        else
        {
            doc_col++;
        }
    }
}

static void draw_status_bar(void)
{
    char top[EDITOR_STATUS_LEN];
    size_t i = 0;

    const char* prefix = "EDIT ";
    while (prefix[i] != '\0' && i < EDITOR_STATUS_LEN - 1)
    {
        top[i] = prefix[i];
        i++;
    }

    size_t j = 0;
    while (editor_filename[j] != '\0' && i < EDITOR_STATUS_LEN - 1)
    {
        top[i++] = editor_filename[j++];
    }

    if (editor_dirty && i < EDITOR_STATUS_LEN - 2)
    {
        top[i++] = ' ';
        top[i++] = '*';
    }
    top[i] = '\0';

    for (size_t x = 0; x < VGA_WIDTH; x++)
    {
        terminal_putentryat(' ', vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), x, 0);
        terminal_putentryat(' ', vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), x,
                            VGA_HEIGHT - 1);
    }

    for (size_t x = 0; top[x] != '\0' && x < VGA_WIDTH; x++)
    {
        terminal_putentryat(top[x], vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), x, 0);
    }

    const char* help = "Ctrl+S save | Esc exit | arrows move";
    for (size_t x = 0; help[x] != '\0' && x < VGA_WIDTH; x++)
    {
        terminal_putentryat(help[x], vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), x,
                            VGA_HEIGHT - 1);
    }

    size_t status_len = strlen(editor_status);
    if (status_len > 0)
    {
        size_t start = 0;
        if (status_len + 1 < VGA_WIDTH)
        {
            start = VGA_WIDTH - status_len - 1;
        }

        for (size_t x = 0; x < status_len && (start + x) < VGA_WIDTH; x++)
        {
            terminal_putentryat(editor_status[x],
                                vga_entry_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREY), start + x,
                                VGA_HEIGHT - 1);
        }
    }
}

static void render_editor(void)
{
    size_t cursor_row;
    size_t cursor_col;
    get_cursor_doc_pos(&cursor_row, &cursor_col);

    if (cursor_row < editor_row_offset)
    {
        editor_row_offset = cursor_row;
    }
    else if (cursor_row >= editor_row_offset + EDITOR_TEXT_ROWS)
    {
        editor_row_offset = cursor_row - EDITOR_TEXT_ROWS + 1;
    }

    terminal_initialize();
    draw_text_rows();
    draw_status_bar();

    if (cursor_row >= editor_row_offset && cursor_row < editor_row_offset + EDITOR_TEXT_ROWS)
    {
        size_t screen_y = 1 + (cursor_row - editor_row_offset);
        size_t screen_x = cursor_col;
        if (screen_x >= VGA_WIDTH)
        {
            screen_x = VGA_WIDTH - 1;
        }
        terminal_setcursorposition(screen_x, screen_y);
    }
    else
    {
        terminal_setcursorposition(0, 1);
    }
}

static void handle_key(unsigned char key, bool* running)
{
    if (key == KEY_ESC)
    {
        *running = false;
        return;
    }

    if ((keyboard.mods & KEY_MOD_CTRL) && (key == 's' || key == 'S'))
    {
        save_file();
        return;
    }

    if (key == KEY_LEFT)
    {
        move_cursor_left();
    }
    else if (key == KEY_RIGHT)
    {
        move_cursor_right();
    }
    else if (key == KEY_UP)
    {
        move_cursor_up();
    }
    else if (key == KEY_DOWN)
    {
        move_cursor_down();
    }
    else if (key == KEY_BACKSPACE)
    {
        delete_char_before_cursor();
    }
    else if (key == KEY_DELETE)
    {
        delete_char_at_cursor();
    }
    else if (key == KEY_ENTER)
    {
        insert_char('\n');
    }
    else if (key >= 32 && key <= 126)
    {
        insert_char((char)key);
    }
}

void editor_open(const char* filename)
{
    copy_filename(filename);

    int bytes_read = ext2_read_file(editor_filename, editor_buffer, EDITOR_MAX_BUFFER - 1);
    if (bytes_read < 0)
    {
        editor_length = 0;
        editor_buffer[0] = '\0';
        set_status("New file");
    }
    else
    {
        editor_length = (size_t)bytes_read;
        editor_buffer[editor_length] = '\0';
        set_status("Loaded");
    }

    editor_cursor = 0;
    editor_row_offset = 0;
    editor_dirty = false;

    bool running = true;
    bool needs_render = true;
    while (running)
    {
        unsigned char pressed_key = 0;
        bool key_found = false;

        for (int i = 0; i < 256; i++)
        {
            if (keyboard.chars[i])
            {
                pressed_key = (unsigned char)i;
                key_found = true;
                keyboard.chars[i] = false;
                break;
            }
        }

        if (key_found)
        {
            handle_key(pressed_key, &running);
            needs_render = true;
        }

        if (running && needs_render)
        {
            render_editor();
            needs_render = false;
        }
    }

    terminal_initialize();
}//
// Created by Bisher Almasri on 2026-04-13.
//

#include "edit.h"
