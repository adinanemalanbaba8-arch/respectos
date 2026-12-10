.RECIPEPREFIX = >

AS      = nasm
CC      = gcc
LD      = ld
OBJCOPY = objcopy

CFLAGS  = -m32 -ffreestanding -fno-pie -fno-stack-protector \
          -fno-asynchronous-unwind-tables -O1 -Wall -Wextra -std=c99

.PHONY: all clean

all: os.img

kernel/kernel.bin: linker.ld kernel/entry.o kernel/kernel.o
> $(LD) -m elf_i386 --no-warn-rwx-segments -T linker.ld -o kernel/kernel.elf \
      kernel/entry.o kernel/kernel.o
> $(OBJCOPY) -O binary kernel/kernel.elf $@

kernel/entry.o: kernel/entry.asm
> $(AS) -f elf32 $< -o $@

kernel/kernel.o: kernel/kernel.c
> $(CC) $(CFLAGS) -c $< -o $@

boot/boot.bin: boot/boot.asm kernel/kernel.bin
> $(AS) -f bin $< -o $@ \
      -D KERNEL_SECTORS=$$(( ( $(shell stat -c%s kernel/kernel.bin) + 511 ) / 512 ))

os.img: boot/boot.bin kernel/kernel.bin
> cat boot/boot.bin kernel/kernel.bin > $@
> truncate -s %512 $@

clean:
> rm -f kernel/*.o kernel/*.elf kernel/kernel.bin boot/boot.bin os.img
