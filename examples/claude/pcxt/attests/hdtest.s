# hdtest.s - the AT hard disk (pcat286.cpp -hd, a disk made by build.sh)
# as a DOS .COM program: IDENTIFY, a sector read by the ports and by INT
# 13h, a write by the ports read back by INT 13h, drive 1 absent, and IRQ
# 14 after each command. Prints "HDTEST ok" or the first failing check.
.code16
.intel_syntax noprefix
.arch i286
.text
.globl _start
.macro CHK want
  mov dx, \want
  call check
.endm
_start:
    cld
    # the INT 76h handler: counts IRQ 14
    push es
    xor ax, ax
    mov es, ax
    mov ax, es:[0x76*4]
    mov [old76], ax
    mov ax, es:[0x76*4+2]
    mov [old76+2], ax
    cli
    mov word ptr es:[0x76*4], offset irq14
    mov es:[0x76*4+2], cs
    sti
    pop es
    in al, 0xA1
    mov [pic1], al
    and al, 0xBF
    out 0xA1, al
    mov dx, 0x3F6
    mov al, 0
    out dx, al
    # IDENTIFY
    mov dx, 0x1F6
    mov al, 0xA0
    out dx, al
    mov dx, 0x1F7
    mov al, 0xEC
    out dx, al
    call waitdrq
    mov dx, 0x1F0
    mov di, offset buf
    push ds
    pop es
    mov cx, 256
    rep insw
    mov ax, [buf+2]
    CHK 40
    mov ax, [buf+6]
    CHK 16
    mov ax, [buf+12]
    CHK 63
    mov ax, [buf+54]
    CHK 0x5343            # "SC": the first character in the high byte
    call waitirq
    # sector 0 by the ports and by INT 13h
    mov dx, 0x1F2
    mov al, 1
    out dx, al
    inc dx
    out dx, al
    inc dx
    mov al, 0
    out dx, al
    inc dx
    out dx, al
    inc dx
    mov al, 0xA0
    out dx, al
    inc dx
    mov al, 0x20
    out dx, al
    call waitdrq
    mov dx, 0x1F0
    mov di, offset buf
    mov cx, 256
    rep insw
    call waitirq
    mov ax, [buf+510]
    CHK 0xAA55
    mov ax, 0x0201
    mov cx, 1
    mov dx, 0x0080
    mov bx, offset buf2
    int 0x13
    mov si, offset buf
    mov di, offset buf2
    mov cx, 256
    repe cmpsw
    mov ax, cx
    CHK 0
    # the last sector (39/15/63) written by the ports, read by INT 13h
    mov ax, 0x0201
    mov cx, 0x273F
    mov dx, 0x0F80
    mov bx, offset save
    int 0x13
    mov di, offset buf
    mov cx, 256
    mov ax, 0x1234
1:  stosw
    inc ax
    loop 1b
    mov dx, 0x1F2
    mov al, 1
    out dx, al
    inc dx
    mov al, 63
    out dx, al
    inc dx
    mov al, 39
    out dx, al
    inc dx
    mov al, 0
    out dx, al
    inc dx
    mov al, 0xAF
    out dx, al
    inc dx
    mov al, 0x30
    out dx, al
    call waitdrq
    mov dx, 0x1F0
    mov si, offset buf
    mov cx, 256
    rep outsw
    call waitirq
    mov ax, 0x0201
    mov cx, 0x273F
    mov dx, 0x0F80
    mov bx, offset buf2
    int 0x13
    mov ax, [buf2+2]
    CHK 0x1235
    mov ax, [buf2+510]
    CHK 0x1234+255
    mov ax, 0x0301
    mov cx, 0x273F
    mov dx, 0x0F80
    mov bx, offset save
    int 0x13
    # drive 1: nothing there
    mov dx, 0x1F6
    mov al, 0xB0
    out dx, al
    inc dx
    in al, dx
    xor ah, ah
    CHK 0
    mov dx, 0x1F6
    mov al, 0xA0
    out dx, al
    # IRQs seen
    mov ax, [irqs]
    CHK 3
    mov al, [pic1]
    out 0xA1, al
    push es
    xor ax, ax
    mov es, ax
    cli
    mov ax, [old76]
    mov es:[0x76*4], ax
    mov ax, [old76+2]
    mov es:[0x76*4+2], ax
    sti
    pop es
    # report
    mov dx, offset s_ok
    cmp word ptr [fails], 0
    je 1f
    mov dx, offset s_bad
1:  mov ah, 9
    int 0x21
    mov ax, 0x4C00
    int 0x21

waitdrq:
    mov dx, 0x1F7
1:  in al, dx
    test al, 0x80
    jnz 1b
    test al, 0x08
    jz 1b
    ret
waitirq:
    mov cx, 0
1:  cmp [irqs], cx
    jne 2f
    loop 1b
2:  ret
irq14:
    push ax
    push dx
    inc word ptr cs:[irqs]
    mov dx, 0x1F7
    in al, dx
    mov al, 0x20
    out 0xA0, al
    out 0x20, al
    pop dx
    pop ax
    iret
check:
    inc word ptr [tno]
    cmp ax, dx
    je 1f
    inc word ptr [fails]
    push ax
    mov ax, [tno]
    add al, '0'
    mov [s_bad+12], al
    pop ax
1:  ret
s_ok: .ascii "HDTEST ok\r\n$"
s_bad: .ascii "HDTEST fail ?\r\n$"
.align 2
tno: .word 0
fails: .word 0
irqs: .word 0
old76: .word 0, 0
pic1: .byte 0
.align 2
buf: .space 512
buf2: .space 512
save: .space 512
