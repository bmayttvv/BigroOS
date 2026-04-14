#include "shell.h"

#include "bin/bigroos/bigroos.h"
#include "bin/edit/edit.h"
#include "bin/snake/snake.h"
#include "fs/ext2/ext2.h"
#include "utils/keyboard.h"
#include "utils/string_utils.h"
#include "utils/disk.h"
#include "utils/vga.h"

#define MAX_INPUT_SIZE 256
#define MAX_HISTORY_SIZE 10

const char* all_commands[] = {"echo", "flappy", "clear", "help", "bigroos", "snake", "testasm",
                              "shell", "ls", "disktest", "touch", "diskspace", "write", "cat", "edit",
                              NULL};

typedef struct
{
    char command[MAX_INPUT_SIZE];
} CommandHistory;

static CommandHistory command_history[MAX_HISTORY_SIZE];
static int history_count = 0;
static int history_position = -1;

static char input_buffer[MAX_INPUT_SIZE];
static int input_position = 0;

void shell_initialize(void)
{
    terminal_initialize();
    terminal_writestring(BigroOS);
    terminal_writestring("BigroOS Shell Initialized\n");
    terminal_writestring("> ");
}

void user_input(char c)
{
    static int escape_sequence = 0;
    if (escape_sequence == 0 && c == '\033')
    {
        escape_sequence = 1;
        return;
    }
    if (escape_sequence == 1 && c == '[')
    {
        escape_sequence = 2;
        return;
    }
    if (escape_sequence == 2)
    {
        escape_sequence = 0;
        if (c == 'A') c = KEY_UP;
        else if (c == 'B') c = KEY_DOWN;
        else if (c == 'C') c = KEY_RIGHT;
        else if (c == 'D') c = KEY_LEFT;
        else return;
    }

    if ((unsigned char)c == KEY_UP)
    {
        if (history_position < history_count - 1)
        {
            while (input_position > 0)
            {
                terminal_backspace();
                input_position--;
            }
            history_position++;
            strcpy(input_buffer, command_history[history_position].command);
            input_position = strlen(input_buffer);
            terminal_writestring(input_buffer);
        }
        return;
    }

    if (c == '\t')
    {
        input_buffer[input_position] = '\0';
        for (int i = 0; all_commands[i] != NULL; i++)
        {
            if (starts_with(all_commands[i], input_buffer))
            {
                while (input_position > 0)
                {
                    terminal_backspace();
                    input_position--;
                }
                strcpy(input_buffer, all_commands[i]);
                input_position = strlen(input_buffer);
                terminal_writestring(input_buffer);
                break;
            }
        }
        return;
    }

    else if ((unsigned char)c == KEY_DOWN)
    {
        if (history_position >= 0)
        {
            while (input_position > 0)
            {
                terminal_backspace();
                input_position--;
            }
            history_position--;
            if (history_position >= 0)
            {
                strcpy(input_buffer, command_history[history_position].command);
                input_position = strlen(input_buffer);
                terminal_writestring(input_buffer);
            }
        }
        return;
    }

    if (c == '\n')
    {
        input_buffer[input_position] = '\0';

        if (input_position > 0)
        {
            if (history_count >= MAX_HISTORY_SIZE)
            {
                for (int i = MAX_HISTORY_SIZE - 1; i > 0; i--)
                {
                    strcpy(command_history[i].command, command_history[i - 1].command);
                }
                history_count = MAX_HISTORY_SIZE;
            }
            else
            {
                for (int i = history_count; i > 0; i--)
                {
                    strcpy(command_history[i].command, command_history[i - 1].command);
                }
                history_count++;
            }
            strcpy(command_history[0].command, input_buffer);
        }

        execute_command(input_buffer);
        input_position = 0;
        history_position = -1;
        terminal_writestring("> ");
    }
    else if (c == '\b')
    {
        if (input_position > 0)
        {
            terminal_backspace();
            input_position--;
        }
    }
    else if (input_position < MAX_INPUT_SIZE - 1)
    {
        input_buffer[input_position++] = c;
        terminal_putchar(c);
    }
}

void execute_command(const char* command)
{
    if (compare_strings(command, "clear") == 0)
    {
        terminal_initialize();
    }
    else if (starts_with(command, "echo"))
    {
        terminal_writestring("\n");
        terminal_writestring(command + 5);
        terminal_writestring("\n");
    }
    else if (compare_strings(command, "") == 0)
    {
        terminal_writestring("\n");
    }
    else if (compare_strings(command, "testasm") == 0) {
        terminal_writestring("\n\n");
        asm volatile (
            "int $0x80"
            :
            : "a"(0), "b"("Hello world!")
        );
        terminal_writestring("\n\n");
    }
    else if (compare_strings(command, "bigroos") == 0)
    {
        terminal_writestring(BigroOS);
    }
    else if (compare_strings(command, "snake") == 0)
    {
        snake_game();
    }
    else if (compare_strings(command, "shell") == 0)
    {
        terminal_initialize();
        shell_initialize();
        history_position = -1;
    }
    else if (compare_strings(command, "ls") == 0)
    {
        terminal_writestring("\n");
        if (ext2_read_directory(2) != 0)
        {
            terminal_writestring("Failed to read directory\n");
        }
    }
    else if (compare_strings(command, "disktest") == 0)
    {
        terminal_writestring("\nTesting disk write/read on sector 100...\n");
        uint8_t write_buf[512];
        uint8_t read_buf[512];
        for (int i = 0; i < 512; i++)
            write_buf[i] = i % 256;

        if (_write_to_disk(100, write_buf, sizeof(write_buf)) != 0)
        {
            terminal_writestring("Write failed!\n");
        }
        else
        {
            terminal_writestring("Write successful, reading back...\n");
            if (_read_from_disk(100, read_buf, sizeof(read_buf)) != 0)
            {
                terminal_writestring("Read failed!\n");
            }
            else
            {
                bool match = true;
                for (int i = 0; i < 512; i++)
                {
                    if (read_buf[i] != write_buf[i])
                    {
                        match = false;
                        break;
                    }
                }
                if (match)
                {
                    terminal_writestring("Disk test PASSED! Integrity verified.\n");
                }
                else
                {
                    terminal_writestring("Disk test FAILED! Data mismatch.\n");
                }
            }
        }
    }
    else if (starts_with(command, "touch "))
    {
        terminal_writestring("\n");
        const char* name = command + 6;
        while (*name == ' ')
            name++; // skip extra spaces
        if (*name == '\0')
        {
            terminal_writestring("Usage: touch <filename>\n");
        }
        else
        {
            if (ext2_create_file(name) == 0)
            {
                terminal_writestring("Created file: ");
                terminal_writestring(name);
                terminal_writestring("\n");
            }
            else
            {
                terminal_writestring("Failed to create file (likely no ext2 FS or no space)\n");
            }
        }
    }
    else if (compare_strings(command, "diskspace") == 0)
    {
        ext2_get_disk_space();
    }
    else if (starts_with(command, "write "))
    {
        terminal_writestring("\n");
        const char* args = command + 6;
        while (*args == ' ')
            args++;

        // Parse: write <filename> <data>
        const char* filename_start = args;
        const char* filename_end = args;
        while (*filename_end != ' ' && *filename_end != '\0')
            filename_end++;

        if (*filename_end == '\0' || filename_end == filename_start)
        {
            terminal_writestring("Usage: write <filename> <data>\n");
        }
        else
        {
            // Extract filename
            char filename[256];
            int len = filename_end - filename_start;
            if (len > 255)
                len = 255;
            for (int i = 0; i < len; i++)
                filename[i] = filename_start[i];
            filename[len] = '\0';

            // Get data
            const char* data = filename_end;
            while (*data == ' ')
                data++;

            if (*data == '\0')
            {
                terminal_writestring("Usage: write <filename> <data>\n");
            }
            else
            {
                uint32_t data_len = 0;
                while (data[data_len] != '\0')
                    data_len++;

                if (ext2_write_file(filename, data, data_len) == 0)
                {
                    terminal_writestring("Wrote ");
                    terminal_writeint(data_len);
                    terminal_writestring(" bytes to ");
                    terminal_writestring(filename);
                    terminal_writestring("\n");
                }
                else
                {
                    terminal_writestring("Failed to write file\n");
                }
            }
        }
    }
    else if (starts_with(command, "cat "))
    {
        terminal_writestring("\n");
        const char* filename = command + 4;
        while (*filename == ' ')
            filename++;

        if (*filename == '\0')
        {
            terminal_writestring("Usage: cat <filename>\n");
        }
        else
        {
            char buffer[4096];
            int bytes_read = ext2_read_file(filename, buffer, sizeof(buffer) - 1);
            if (bytes_read > 0)
            {
                buffer[bytes_read] = '\0';
                terminal_writestring(buffer);
                terminal_writestring("\n");
            }
            else if (bytes_read == 0)
            {
                terminal_writestring("(empty file)\n");
            }
            else
            {
                terminal_writestring("Failed to read file\n");
            }
        }
    }
    else if (starts_with(command, "edit "))
    {
        const char* filename = command + 5;
        while (*filename == ' ')
            filename++;

        if (*filename == '\0')
        {
            terminal_writestring("\nUsage: edit <filename>\n");
        }
        else
        {
            editor_open(filename);
        }
    }

    else if (compare_strings(command, "help") == 0)
    {
        terminal_writestring("\n");
        terminal_writestring("echo <str> - prints a string\n");
        terminal_writestring("clear - clears the screen\n");
        terminal_writestring("bigroos - prints the BigroOs startup message\n");
        terminal_writestring("snake - play the snake game\n");
        terminal_writestring("shell - resets the shell\n");
        terminal_writestring("ls - list files in the root directory\n");
        terminal_writestring("disktest - test disk read/write capability\n");
        terminal_writestring("touch <filename> - create an empty file\n");
        terminal_writestring("diskspace - show filesystem disk usage\n");
        terminal_writestring("write <filename> <data> - write data to a file\n");
        terminal_writestring("cat <filename> - display file contents\n");
        terminal_writestring("edit <filename> - open basic text editor\n");
        terminal_writestring("help - prints this help\n");
    }
    else
    {
        terminal_writestring("\n");
        terminal_writestring("Unknown command: ");
        terminal_writestring(command);
        terminal_writestring("\n");
    }
}

int compare_strings(const char* str1, const char* str2)
{
    while (*str1 && *str2 && *str1 == *str2)
    {
        str1++;
        str2++;
    }
    return *str1 - *str2;
}

int starts_with(const char* str, const char* prefix)
{
    while (*prefix)
    {
        if (*str++ != *prefix++)
        {
            return 0;
        }
    }
    return 1;
}