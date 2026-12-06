# mstest.s - MSTEST.COM: the mouse through its driver (INT 33h). Prints
# the reset's answer (FFFF: a driver) and the buttons, then the position
# and buttons each time they change, until a key is pressed:
#   x y buttons    (hex; buttons: 1 left, 2 right)
# With CuteMouse (FreeDOS's CTMOUSE, which needs a 186: the AT, or the XT
# with -286) and pcxt's {M dx,dy,buttons} key script items:
#   Scinc pcat286.cpp -b disk.img -d 2300 -K 1100 -k 'b:|ctmouse|{--}{--}mstest|{--}{M10,0,0}{--}{M0,20,1}{--}x'
    .code16
    .arch i8086
    .text
    .globl _start
_start:
    xor %ax,%ax
    int $0x33
    call puthex          # FFFF: a driver
    mov %bx,%ax
    call puthex          # buttons
    call crlf
    movw $0xFFFF,lastx
loop:
    mov $1,%ah
    int $0x16
    jnz done
    mov $3,%ax
    int $0x33
    cmp lastx,%cx
    jne show
    cmp lasty,%dx
    jne show
    cmp lastb,%bx
    je loop
show:
    mov %cx,lastx
    mov %dx,lasty
    mov %bx,lastb
    mov %cx,%ax
    call puthex
    mov lasty,%ax
    call puthex
    mov lastb,%ax
    call puthex
    call crlf
    jmp loop
done:
    xor %ah,%ah
    int $0x16
    ret
crlf:
    mov $13,%dl
    mov $2,%ah
    int $0x21
    mov $10,%dl
    mov $2,%ah
    int $0x21
    ret
puthex:
    push %ax
    mov $4,%cx
1:  rol %ax
    rol %ax
    rol %ax
    rol %ax
    push %ax
    and $15,%al
    add $'0',%al
    cmp $'9',%al
    jbe 2f
    add $7,%al
2:  mov %al,%dl
    mov $2,%ah
    push %cx
    int $0x21
    pop %cx
    pop %ax
    loop 1b
    mov $' ',%dl
    mov $2,%ah
    int $0x21
    pop %ax
    ret
lastx: .word 0
lasty: .word 0
lastb: .word 0
