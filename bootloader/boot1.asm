[bits 16]
[org 0x7C00]

start:
    cli

    mov [boot_drive] , dl   ; 先存 BIOS 传进来的驱动器号

    xor ax , ax
    mov ds , ax
    mov es , ax
    mov ss , ax
    mov sp , 0x7C00

    mov si , msg
    call print

    mov ah , 0x02
    mov al , 8              ; boot2 很小，读 8 扇区（4KB）足够
    mov ch , 0
    mov cl , 2
    mov dh , 0
    mov dl , [boot_drive]
    mov bx , 0x7E00
    int 0x13

    jc read_error

    jmp 0x7E00

read_error:
    mov si , msg_err
    call print
    jmp hlt

print:
    pusha
.next:
    lodsb
    or al , al
    jz .done
    mov ah , 0x0E
    mov bx , 0x0007
    int 0x10
    jmp .next
.done:
    popa
    ret

hlt:
    hlt
    jmp hlt

msg db "boot1" , 0x0D , 0x0A , 0
msg_err db "Read_err" , 0x0D , 0x0A , 0
boot_drive db 0

times 510 - ($ - $$) db 0
dw 0xAA55