#include "isr.h"

#include "idt.h"

#define NUM_ISRS 129

extern void _isr0(struct Registers*);
extern void _isr1(struct Registers*);
extern void _isr2(struct Registers*);
extern void _isr3(struct Registers*);
extern void _isr4(struct Registers*);
extern void _isr5(struct Registers*);
extern void _isr6(struct Registers*);
extern void _isr7(struct Registers*);
extern void _isr8(struct Registers*);
extern void _isr9(struct Registers*);
extern void _isr10(struct Registers*);
extern void _isr11(struct Registers*);
extern void _isr12(struct Registers*);
extern void _isr13(struct Registers*);
extern void _isr14(struct Registers*);
extern void _isr15(struct Registers*);
extern void _isr16(struct Registers*);
extern void _isr17(struct Registers*);
extern void _isr18(struct Registers*);
extern void _isr19(struct Registers*);
extern void _isr20(struct Registers*);
extern void _isr21(struct Registers*);
extern void _isr22(struct Registers*);
extern void _isr23(struct Registers*);
extern void _isr24(struct Registers*);
extern void _isr25(struct Registers*);
extern void _isr26(struct Registers*);
extern void _isr27(struct Registers*);
extern void _isr28(struct Registers*);
extern void _isr29(struct Registers*);
extern void _isr30(struct Registers*);
extern void _isr31(struct Registers*);
extern void _isr32(struct Registers*);
extern void _isr33(struct Registers*);
extern void _isr34(struct Registers*);
extern void _isr35(struct Registers*);
extern void _isr36(struct Registers*);
extern void _isr37(struct Registers*);
extern void _isr38(struct Registers*);
extern void _isr39(struct Registers*);
extern void _isr40(struct Registers*);
extern void _isr41(struct Registers*);
extern void _isr42(struct Registers*);
extern void _isr43(struct Registers*);
extern void _isr44(struct Registers*);
extern void _isr45(struct Registers*);
extern void _isr46(struct Registers*);
extern void _isr47(struct Registers*);
extern void _isr128(struct Registers*);

static void (*stubs[NUM_ISRS])(struct Registers*) = {
    [0] = _isr0,   [1] = _isr1,   [2] = _isr2,   [3] = _isr3,   [4] = _isr4,   [5] = _isr5,   [6] = _isr6,
    [7] = _isr7,   [8] = _isr8,   [9] = _isr9,   [10] = _isr10, [11] = _isr11, [12] = _isr12, [13] = _isr13,
    [14] = _isr14, [15] = _isr15, [16] = _isr16, [17] = _isr17, [18] = _isr18, [19] = _isr19, [20] = _isr20,
    [21] = _isr21, [22] = _isr22, [23] = _isr23, [24] = _isr24, [25] = _isr25, [26] = _isr26, [27] = _isr27,
    [28] = _isr28, [29] = _isr29, [30] = _isr30, [31] = _isr31, [32] = _isr32, [33] = _isr33, [34] = _isr34,
    [35] = _isr35, [36] = _isr36, [37] = _isr37, [38] = _isr38, [39] = _isr39, [40] = _isr40, [41] = _isr41,
    [42] = _isr42, [43] = _isr43, [44] = _isr44, [45] = _isr45, [46] = _isr46, [47] = _isr47, [128] = _isr128
};

static const char* exceptions[32] = {"Divide by zero",
                                     "Debug",
                                     "NMI",
                                     "Breakpoint",
                                     "Overflow",
                                     "OOB",
                                     "Invalid opcode",
                                     "No coprocessor",
                                     "Double fault",
                                     "Coprocessor segment overrun",
                                     "Bad TSS",
                                     "Segment not present",
                                     "Stack fault",
                                     "General protection fault",
                                     "Page fault",
                                     "Unrecognized interrupt",
                                     "Coprocessor fault",
                                     "Alignment check",
                                     "Machine check",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED",
                                     "RESERVED"};

static struct
{
    unsigned int index;
    void (*stub)(struct Registers*);
} isrs[NUM_ISRS];

static void (*handlers[NUM_ISRS])(struct Registers*) = {0};

void isr_install(unsigned int i, void (*handler)(struct Registers*))
{
    handlers[i] = handler;
}

// referenced from start.S
void isr_handler(struct Registers* regs)
{
    if (handlers[regs->int_no])
    {
        handlers[regs->int_no](regs);
    }
}

#include "utils/util.h"
#include "vga.h"

static void exception_handler(struct Registers* regs)
{
    terminal_writestring("EXCEPTION: ");
    if (regs->int_no < 32)
    {
        terminal_writestring(exceptions[regs->int_no]);
    }
    else
    {
        terminal_writestring("Unknown");
    }
    terminal_writestring("\nHALTING");

    CLI();
    while (1)
    {
        asm("hlt");
    }
}

void syscall_handler(struct Registers* regs) {
    switch (regs->eax) {
    case 0:
        terminal_writestring((char*)regs->ebx);
        break;
    }
}

void isr_init()
{
    for (unsigned int i = 0; i < NUM_ISRS; i++)
    {
        if (stubs[i])
        {
            isrs[i].index = i;
            isrs[i].stub = stubs[i];
            idt_set(isrs[i].index, isrs[i].stub, 0x08, 0x8E);
        }
    }

    for (unsigned int i = 0; i < 32; i++)
    {
        isr_install(i, exception_handler);
    }
    isr_install(128, syscall_handler);
}
