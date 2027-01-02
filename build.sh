set -e

rm -f ./build/*.*
rm -f log.txt

export PATH=$PATH:/c/i686-elf-tools-windows/bin

nasm -I ./kernel/ -f elf32 ./kernel/isr.asm -o ./build/isr_.o

i686-elf-g++ -ffreestanding -m32 -c ./kernel/kernel.cpp -o ./build/kernel.o -O0 -fno-pie -fno-exceptions -fno-rtti
i686-elf-g++ -ffreestanding -m32 -c ./kernel/vbe.cpp -o ./build/vbe.o -O3 -fno-pie -fno-exceptions -fno-rtti
i686-elf-g++ -ffreestanding -m32 -c ./kernel/io.cpp -o ./build/io.o -O2 -fno-pie -fno-exceptions -fno-rtti
i686-elf-g++ -ffreestanding -m32 -c ./kernel/pic.cpp -o ./build/pic.o -O0 -fno-pie -fno-exceptions -fno-rtti
i686-elf-g++ -ffreestanding -m32 -c ./kernel/idt.cpp -o ./build/idt.o -O0 -fno-pie -fno-exceptions -fno-rtti
i686-elf-g++ -ffreestanding -m32 -c ./kernel/isr.cpp -o ./build/isr.o -O0 -fno-pie -fno-exceptions -fno-rtti
i686-elf-g++ -ffreestanding -m32 -c ./kernel/pit.cpp -o ./build/pit.o -O0 -fno-pie -fno-exceptions -fno-rtti
i686-elf-g++ -ffreestanding -m32 -c ./kernel/dirty.cpp -o ./build/dirty.o -O2 -fno-pie -fno-exceptions -fno-rtti

i686-elf-ld -T ./kernel/linker.ld ./build/kernel.o ./build/pit.o ./build/dirty.o ./build/isr.o ./build/isr_.o ./build/idt.o ./build/vbe.o ./build/io.o ./build/pic.o -o ./build/kernel.elf

i686-elf-objcopy -O binary ./build/kernel.elf ./build/kernel.bin

KERNEL_SIZE=$(stat -c%s "./build/kernel.bin")
KERNEL_SECTORS=$(( (KERNEL_SIZE + 511) / 512 ))

echo "KERNEL_SECTORS equ $KERNEL_SECTORS" > ./bootloader/kernel_info.inc

nasm -I ./bootloader/ -f bin ./bootloader/boot1.asm -o ./build/boot1.bin
nasm -I ./bootloader/ -f bin ./bootloader/boot2.asm -o ./build/boot2.bin

cat ./build/boot1.bin ./build/boot2.bin > ./build/boot.bin

dd if=/dev/zero of=os.img bs=512 count=2880
#mkfs.fat -F 12 -f 2 -r 224 -s 18 -S 512 os.img

dd if=./build/boot.bin of=os.img seek=0 bs=512 conv=notrunc
dd if=./build/kernel.bin of=os.img seek=8 bs=512 conv=notrunc

qemu-system-i386 -drive format=raw,file=os.img,if=floppy -D log.txt -serial stdio -d int,cpu_reset,guest_errors,page -m 32M -accel tcg,thread=multi -no-reboot -cpu max

rm -f ./build/*.*
rm -f ./bootloader/kernel_info.inc
rm -f os.img