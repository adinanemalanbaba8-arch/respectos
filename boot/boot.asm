; загрузчик (сектор 0, 512 байт)

[BITS 16]
[ORG 0x7C00]

%ifndef KERNEL_SECTORS
; размер ядра в секторах, задаётся при сборке
%define KERNEL_SECTORS 64
%endif

; куда загрузить ядро
KERNEL_ADDR   equ 0x10000
; сюда загрузчик положит данные о памяти
MEM_INFO     equ 0x7E00

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    ; стек растёт вниз от загрузчика
    mov sp, 0x7C00
    sti
    ; BIOS передаёт номер диска в DL
    mov [boot_drive], dl

    mov si, msg_boot
    call bios_print

    ; Размер памяти: int 15h AX=0E801h
    ; CX = КиБ между 1 МБ и 16 МБ, DX = блоки по 64 КиБ свыше 16 МБ
    mov ax, 0xE801
    int 0x15
    jc .no_mem
    xor eax, eax
    mov ax, cx
    shl edx, 6
    add eax, edx
    mov [MEM_INFO], eax
    jmp .mem_done
.no_mem:
    mov dword [MEM_INFO], 0
.mem_done:

    ; Проверка расширений LBA (int 13h AH=41h)
    mov ah, 0x41
    mov bx, 0x55AA
    mov dl, [boot_drive]
    int 0x13
    jc disk_error
    cmp bx, 0xAA55
    jne disk_error

    ; Чтение ядра в память (int 13h AH=42h, пакет DAP)
    mov si, dap
    mov dl, [boot_drive]
    mov ah, 0x42
    int 0x13
    jc disk_error

    mov si, msg_pm
    call bios_print

    ; Линия A20 через порт 92h
    in al, 0x92
    or al, 2
    out 0x92, al

    ; Переход в защищённый режим
    cli
    lgdt [gdt_descriptor]
    mov eax, cr0
    ; бит PE
    or eax, 1
    mov cr0, eax
    jmp CODE_SEG:pm_entry

[BITS 32]
pm_entry:
    mov ax, DATA_SEG
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax
    ; стек ядра
    mov esp, 0x90000
    ; точка входа ядра
    jmp KERNEL_ADDR

bios_print:
    lodsb
    or al, al
    jz .done
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp bios_print
.done:
    ret

disk_error:
    mov si, msg_err
    call bios_print
.hang:
    cli
    hlt
    jmp .hang

; Пакет DAP для чтения секторов ядра
dap:
        ; размер пакета
    db 0x10
    ; зарезервировано
    db 0
    ; сколько секторов читать
    dw KERNEL_SECTORS
    ; смещение буфера
    dw 0x0000
    ; сегмент буфера: 0x1000:0000 = 0x10000
    dw 0x1000
    ; начальный LBA (сектор 1, сразу после MBR)
    dq 1

align 8
gdt_start:
        ; нулевой дескриптор
    dq 0
gdt_code:
        ; код: база 0, лимит 4 ГБ
    dw 0xFFFF, 0x0000, 0x9A00, 0x00CF
gdt_data:
        ; данные
    dw 0xFFFF, 0x0000, 0x9200, 0x00CF
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE_SEG equ gdt_code - gdt_start
DATA_SEG equ gdt_data - gdt_start

boot_drive: db 0
msg_boot: db "RespectOS bootloader, loading kernel", 13, 10, 0
msg_pm:   db "Entering protected mode", 13, 10, 0
msg_err:  db "Disk error", 13, 10, 0

times 510-($-$$) db 0
dw 0xAA55
