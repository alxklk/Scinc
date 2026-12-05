# fpuchk.s - the AT's 287 beyond its arithmetic (fputest.s does that), as
# a DOS .COM program: the state after FNINIT, an unmasked exception
# reaching INT 2 through IRQ 13 (the AT BIOS's INT 75h) with the
# destination left as it was, FSTENV's real mode layout (the instruction's
# 20 bit address and opcode, the tags) and the exceptions it masks,
# FSAVE and FRSTOR, FFREE's tags. Prints "FPUCHK ok" or the first check
# that failed.
.code16
.intel_syntax noprefix
.arch i286
.arch .287
.text
.globl _start
.macro CHK want
  mov dx, \want
  call check
.endm
_start:
    cld
    # 1-2: FNINIT's control and status words
    fninit
    fnstcw [w]
    mov ax, [w]
    CHK 0x037F
    fnstsw [w]
    mov ax, [w]
    CHK 0
    # INT 2: counts, clears the exception
    push es
    xor ax, ax
    mov es, ax
    mov ax, es:[8]
    mov [old2], ax
    mov ax, es:[10]
    mov [old2+2], ax
    cli
    mov word ptr es:[8], offset nmi
    mov es:[10], cs
    sti
    pop es
    # 3-5: 1/0 with the divide by zero exception unmasked
    fldcw [cw_ze]
    fld1
    fldz
    fdivp st(1), st
    nop
    nop
    mov ax, [nmis]
    CHK 1
    mov ax, [nmisw]
    and ax, 0x80BF
    CHK 0x8084              # B, ES, ZE
    fnstsw [w]
    mov ax, [w]
    and ax, 0x38FF
    CHK 0x3000              # TOP 6: not popped; the flags cleared
    # 6: the divisor still there
    fstp qword ptr [d]
    mov ax, [d+6]
    CHK 0
    fninit
    # 7-12: FSTENV in real mode
    fldcw [cw_ze]
ins:
    fld1
    fnstenv [env]
    mov ax, [env]
    CHK 0x037B
    fnstcw [w]
    mov ax, [w]
    CHK 0x037F              # FSTENV masks them all
    mov ax, [env+4]
    CHK 0x3FFF              # register 7 valid, the rest empty
    # the instruction's 20 bit address: CS*16+IP, its top 4 bits with
    # the opcode's 11
    mov ax, cs
    mov cx, ax
    shl ax, 4
    shr cx, 12
    add ax, offset ins
    adc cx, 0
    mov dx, ax
    mov ax, [env+6]
    push cx
    call check
    pop cx
    shl cx, 12
    or cx, 0x01E8           # D9 E8: FLD1
    mov dx, cx
    mov ax, [env+8]
    call check
    fldenv [env]
    fnstcw [w]
    mov ax, [w]
    CHK 0x037B
    # 13-18: FSAVE, the reset after it, FRSTOR
    fninit
    fldpi
    fld1
    fadd st, st(0)
    fsave [sv]
    fnstcw [w]
    mov ax, [w]
    CHK 0x037F
    fnstsw [w]
    mov ax, [w]
    CHK 0
    mov ax, [sv+14+6]
    CHK 0x8000              # ST(0) 2.0: the integer bit
    mov ax, [sv+14+8]
    CHK 0x4000
    frstor [sv]
    fstp qword ptr [d]
    mov ax, [d+6]
    CHK 0x4000              # 2.0
    fstp qword ptr [d]
    mov ax, [d+6]
    CHK 0x4009              # pi
    # 19-20: FFREE, and the stack underflow it makes
    fninit
    fld1
    fld1
    ffree st(1)
    fnstenv [env]
    mov ax, [env+4]
    CHK 0xCFFF              # register 6 valid, 7 freed
    fninit
    fld1
    fstp st(0)
    fld1
    fcom st(1)
    fnstsw ax
    and ax, 0x4501
    CHK 0x4501              # unordered, invalid
    # the old INT 2
    push es
    xor ax, ax
    mov es, ax
    cli
    mov ax, [old2]
    mov es:[8], ax
    mov ax, [old2+2]
    mov es:[10], ax
    sti
    pop es
    fninit
    mov dx, offset s_ok
    cmp word ptr [fails], 0
    je 1f
    mov dx, offset s_bad
1:  mov ah, 9
    int 0x21
    mov ax, 0x4C00
    int 0x21

nmi:
    push ax
    inc word ptr cs:[nmis]
    fnstsw cs:[nmisw]
    fnclex
    pop ax
    iret

check:
    inc word ptr [tno]
    cmp ax, dx
    je 1f
    cmp word ptr [fails], 0
    jne 2f
    push ax
    mov ax, [tno]
    aam
    add ax, 0x3030
    mov [s_bad+12], ah
    mov [s_bad+13], al
    pop ax
2:  inc word ptr [fails]
1:  ret

s_ok: .ascii "FPUCHK ok\r\n$"
s_bad: .ascii "FPUCHK fail ??\r\n$"
.align 2
cw_ze: .word 0x037B
w: .word 0
tno: .word 0
fails: .word 0
nmis: .word 0
nmisw: .word 0
old2: .word 0, 0
d: .space 8
env: .space 14
sv: .space 94
