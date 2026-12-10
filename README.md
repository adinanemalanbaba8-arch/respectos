# RespectOS

Лабораторная работа «Мини-ядро и собственный загрузчик».

- `boot/boot.asm` — загрузчик (512 байт)
- `kernel/` — точка входа и ядро на Си
- Добавленные команды: `color <0-15>`, `add <a> <b>`

## Сборка и запуск

    make
    qemu-system-i386 -drive file=os.img,format=raw
