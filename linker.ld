ENTRY(_start)
SECTIONS
{
    . = 0x10000;
    .text : ALIGN(4)
    {
        *(.text.entry)
        *(.text .text.*)
    }
    .rodata : ALIGN(4)
    {
        *(.rodata .rodata.*)
    }
    .data : ALIGN(4)
    {
        *(.data)
    }
    .bss : ALIGN(4)
    {
        *(COMMON)
        *(.bss)
    }
    /DISCARD/ :
    {
        *(.eh_frame)
        *(.note*)
        *(.comment)
    }
}
