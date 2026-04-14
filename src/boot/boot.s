    .set ALIGN,    1<<0
    .set MEMINFO,  1<<1
    .set VIDEO,    1<<2
    .set FLAGS,    ALIGN | MEMINFO | VIDEO
    .set MAGIC,    0x1BADB002
    .set CHECKSUM, -(MAGIC + FLAGS)

    .section .multiboot
    .align 4
    .long MAGIC
    .long FLAGS
    .long CHECKSUM
    .long 0          # header_addr
    .long 0          # load_addr
    .long 0          # load_end_addr
    .long 0          # bss_end_addr
    .long 0          # entry_addr
    .long 0          # mode_type: 0 = linear graphics
    .long 1024       # width
    .long 768        # height
    .long 32         # depth

    .section .bss
    .align 16
    stack_bottom:
    .skip 16384 # 16 KiB
    stack_top:

    .section .text

    /* Simple GDT */
    .align 4
    gdt_start:
    gdt_null:
        .long 0, 0
    gdt_code:
        .word 0xffff, 0
        .byte 0, 0x9a, 0xcf, 0
    gdt_data:
        .word 0xffff, 0
        .byte 0, 0x92, 0xcf, 0
    gdt_end:

    gdt_ptr:
        .word gdt_end - gdt_start - 1
        .long gdt_start

    .global idt_load
    .type idt_load, @function
    idt_load:
        mov 4(%esp), %eax
        lidt (%eax)
        ret

    .macro ISR_NO_ERR index
        .global _isr\index
        _isr\index:
            cli
            push $0
            push $\index
            jmp isr_common
    .endm

    .macro ISR_ERR index
        .global _isr\index
        _isr\index:
            cli
            push $\index
            jmp isr_common
    .endm

    ISR_NO_ERR 0
    ISR_NO_ERR 1
    ISR_NO_ERR 2
    ISR_NO_ERR 3
    ISR_NO_ERR 4
    ISR_NO_ERR 5
    ISR_NO_ERR 6
    ISR_NO_ERR 7
    ISR_ERR 8
    ISR_NO_ERR 9
    ISR_ERR 10
    ISR_ERR 11
    ISR_ERR 12
    ISR_ERR 13
    ISR_ERR 14
    ISR_NO_ERR 15
    ISR_NO_ERR 16
    ISR_NO_ERR 17
    ISR_NO_ERR 18
    ISR_NO_ERR 19
    ISR_NO_ERR 20
    ISR_NO_ERR 21
    ISR_NO_ERR 22
    ISR_NO_ERR 23
    ISR_NO_ERR 24
    ISR_NO_ERR 25
    ISR_NO_ERR 26
    ISR_NO_ERR 27
    ISR_NO_ERR 28
    ISR_NO_ERR 29
    ISR_NO_ERR 30
    ISR_NO_ERR 31
    ISR_NO_ERR 32
    ISR_NO_ERR 33
    ISR_NO_ERR 34
    ISR_NO_ERR 35
    ISR_NO_ERR 36
    ISR_NO_ERR 37
    ISR_NO_ERR 38
    ISR_NO_ERR 39
    ISR_NO_ERR 40
    ISR_NO_ERR 41
    ISR_NO_ERR 42
    ISR_NO_ERR 43
    ISR_NO_ERR 44
    ISR_NO_ERR 45
    ISR_NO_ERR 46
    ISR_NO_ERR 47
    ISR_NO_ERR 128

    /* defined in isr.c */
    .extern isr_handler
    .type isr_handler, @function

    isr_common:
        pusha
        push %ds
        push %es
        push %fs
        push %gs

        mov $0x10, %ax
        mov %ax, %ds
        mov %ax, %es
        mov %ax, %fs
        mov %ax, %gs
        cld

        push %esp
        call isr_handler
        add $4, %esp

        pop %gs
        pop %fs
        pop %es
        pop %ds

        popa

        add $8, %esp
        iret


    .global _start
    .type _start, @function
    _start:
        cli
        
        # Save multiboot magic (eax) and info pointer (ebx) into ecx and edx
        # because the segment reloading below will clobber ax.
        mov %eax, %ecx
        mov %ebx, %edx
        
        # Load GDT
        lgdt (gdt_ptr)
        
        # Perform long jump to set CS
        ljmp $0x08, $.reload_segments
        
    .reload_segments:
        # Set up data segments
        mov $0x10, %ax
        mov %ax, %ds
        mov %ax, %es
        mov %ax, %fs
        mov %ax, %gs
        mov %ax, %ss
        
        # Set up stack
        mov $stack_top, %esp

        # push multiboot info (previously saved in edx, ecx)
        push %edx
        push %ecx

        # Call kernel entry
        call kernel_main

        # Infinity loop
        cli
    1:	hlt
        jmp 1b

    .size _start, . - _start

