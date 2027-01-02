ENTRY(kernel_main)

SECTIONS
{
    . = 0x20000;

    __kernel_start = .;

    .text ALIGN(4) :
    {
        *(.text.entry)
        *(.text*)
    }

    .rodata ALIGN(4) :
    {
        *(.rodata*)
    }

    .data ALIGN(4) :
    {
        *(.data*)
    }

    .bss ALIGN(4) (NOLOAD) :
    {
        __bss_start = .;
        *(.bss*)
        __bss_end = .;
    }

    __kernel_end = .;
}