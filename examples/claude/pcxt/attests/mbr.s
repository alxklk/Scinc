# mbr.s - a master boot record: moves itself to 0:0600, loads the active
# partition's first sector to 0:7C00 and jumps there (DL: the drive)
.code16
.intel_syntax noprefix
.arch i286
.text
.globl _start
_start:
    cli
    xor ax, ax
    mov ss, ax
    mov sp, 0x7C00
    mov ds, ax
    mov es, ax
    sti
    cld
    mov si, 0x7C00
    mov di, 0x600
    mov cx, 256
    rep movsw
    .byte 0xEA
    .word 0x600+(go-_start), 0
go:
    mov si, 0x600+446
    mov cx, 4
1:  cmp byte ptr [si], 0x80
    je 2f
    add si, 16
    loop 1b
    int 0x18
2:  mov dh, [si+1]
    mov cx, [si+2]
    mov bx, 0x7C00
    mov ax, 0x0201
    int 0x13
    jc 3f
    cmp word ptr [0x7DFE], 0xAA55
    jne 3f
    .byte 0xEA
    .word 0x7C00, 0
3:  int 0x18
