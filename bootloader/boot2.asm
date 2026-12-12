[bits 16]
[org 0x7E00]

start:
    cli

    xor ax , ax
    mov ds , ax
    mov es , ax
    mov ss , ax
    mov sp , 0x9000


    mov si , msg
    call print

    mov cx , 0x144   ;获取显存
    mov ax , 0x1000
    mov es , ax
    xor di,di
    mov ax , 0x4F01
    int 0x10
    cmp ax , 0x004F
    jne vbe_error

    mov ax , 0x1000  ;设置
    mov es , ax
    xor di , di
    mov ax , 0x4F02
    mov bx , 0x4144         ; VBE 1024x768x32 (Bochs 模式 0x144) + LFB
    int 0x10
    cmp ax , 0x004F
    jne vbe_error

    ; ---- 设完模式后重新查询"当前模式"，拿真实参数 ----
    ; 不要用 4F02 之前查到的值，BIOS 可能落到别的模式
    mov ax , 0x4F03
    int 0x10                ; BX = 当前模式号
    mov cx , bx
    mov ax , 0x1000
    mov es , ax
    xor di , di
    mov ax , 0x4F01
    int 0x10
    cmp ax , 0x004F
    jne vbe_error

    mov ax , 0x1000
    mov es , ax
    mov eax , [es:0x28]     ; PhysBasePtr
    mov [0x8000] , eax
    movzx eax , word [es:0x10]   ; BytesPerScanLine
    mov [0x8004] , eax
    movzx eax , word [es:0x12]   ; XResolution
    mov [0x8008] , eax
    movzx eax , word [es:0x14]   ; YResolution
    mov [0x800C] , eax

    push ax
    in al , 0x64
    test al , 2
    jnz $-4
    mov al , 0xD1
    out 0x64 , al
    in al , 0x64
    test al , 2
    jnz $-4
    mov al , 0xDF
    out 0x60 , al
    pop ax

    ; ---- 用 CHS 读内核（本机 BIOS 对软盘不支持 EDD/LBA 扩展读）----
    ; 内核在 LBA 8。软盘几何：18 扇区/磁道，2 磁头
    ;   LBA 8 -> C=0, H=0, S=9
    ; 目标：ES:BX = 0x2000:0x0000 = 物理 0x20000（与 linker.ld 一致）
    ; 内核很小，读 2 个扇区（1KB）足够
    mov ax , 0x2000
    mov es , ax
    xor bx , bx
    mov ch , 0              ; 柱面 0
    mov dh , 0              ; 磁头 0
    mov cl , 9              ; 起始扇区 9（LBA 8）
    mov al , 8              ; 读个扇区
    mov dl , [BOOT_DRIVE]
    mov ah , 0x02           ; CHS 读
    int 0x13
    jc read_error

done_reading:

    lgdt [gdt]

    mov eax , cr0
    or eax , 0x1
    mov cr0 , eax
    jmp 0x08:init_pm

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

vbe_error:
    mov di , 0xB800
    mov ax , 0x4F48
    mov [di] , ax
.A:
    hlt
    jmp .A

msg db "boot2" , 0x0D , 0x0A , 0
msg_err db "boot2 Read_err" , 0x0D , 0x0A , 0
align 4
BOOT_DRIVE db 0

gdt_start:
    dq 0
gdt_code:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 0b10011010
    db 0b11001111
    db 0x00
gdt_data:
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 0b10010010
    db 0b11001111
    db 0x00
gdt_end:

gdt:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE_SEG equ gdt_code - gdt_start
DATA_SEG equ gdt_data - gdt_start

[bits 32]

init_pm:
    mov ax , DATA_SEG
    mov ds , ax
    mov es , ax
    mov fs , ax
    mov gs , ax
    mov ss , ax
    mov esp , 0x90000
    xor ebp, ebp

    cli

    mov eax , cr0
    and eax , 0xFFFFFFFB     ; 清 CR0.EM (bit2)，允许协处理器/SSE
    or  eax , 0x2            ; 置 CR0.MP (bit1)
    mov cr0 , eax

    mov eax , cr4
    or  eax , 0x600          ; 置 OSFXSR(bit9) + OSXMMEXCPT(bit10)
    mov cr4 , eax

    jmp 0x08:0x20000

hang:
    hlt
    jmp hang

read_error:
    mov si , msg_err
    call print
    jmp hang