; точка входа ядра (32-битный защищённый режим)

[BITS 32]

section .text.entry
global _start
extern kmain

_start:
        ; стек ядра
    mov esp, 0x90000
    call kmain

.hang:
    cli
    hlt
    jmp .hang
