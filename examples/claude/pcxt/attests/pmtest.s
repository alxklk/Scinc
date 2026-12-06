# pmtest.s - tests of the 286's protected mode and the AT's services, as
# a DOS .COM program. Prints the checks that fail, and the count.
#
#   as --32 -o pmtest.o pmtest.s
#   ld -m elf_i386 -Ttext=0x100 -e _start --oformat binary -o PMTEST.COM pmtest.o
.code16
.intel_syntax noprefix
.arch i286
.text
.globl _start

.macro FARJMP sel, off
  .byte 0xEA
  .word \off
  .word \sel
.endm
.macro FARCALL sel, off
  .byte 0x9A
  .word \off
  .word \sel
.endm
# check: ax == want
.macro CHK want
  mov dx, \want
  call check
.endm
# an exception is expected at the next instruction; it goes on at \label
.macro EXPECT label
  mov word ptr [excn], 0xFFFF
  mov word ptr [exce], 0xFFFF
  mov word ptr [resume], offset \label
.endm
# ZF into ax (1 set)
.macro ZFAX
  mov ax, 0
  jnz 9f
  mov ax, 1
9:
.endm

.equ CODE0, 0x08
.equ DATA0, 0x10
.equ VIDEO, 0x18
.equ EXT, 0x20
.equ RODATA, 0x28
.equ SMALL, 0x30
.equ NOTPRES, 0x38
.equ CODE3, 0x40
.equ DATA3, 0x48
.equ CGATE, 0x50
.equ TSS1, 0x58
.equ TSS2, 0x60
.equ LDTD, 0x68
.equ EXPDN, 0x70
.equ TGATE, 0x78
.equ JGATE, 0x80
.equ EXPDN3, 0x88
.equ CONF0, 0x90

.equ R0SP, 0xF800
.equ R3SP, 0xF000
.equ T2SP, 0xE800

_start:
    mov [savesp], sp
    cld
    call rm_tests
    # the descriptors' bases: + the program's linear address
    mov ax, cs
    mov dx, ax
    shr dx, 12
    shl ax, 4
    mov si, offset relocs
1:  mov bx, [si]
    cmp bx, 0
    je 2f
    add [bx+2], ax
    adc [bx+4], dl
    add si, 2
    jmp 1b
2:  # the IDT: interrupt gates DPL 0 to the exception stubs
    mov bx, offset idt
    mov si, offset excs
    mov cx, 32
3:  mov di, [si]
    mov [bx], di
    mov word ptr [bx+2], CODE0
    mov word ptr [bx+4], 0x8600
    mov word ptr [bx+6], 0
    add bx, 8
    add si, 2
    loop 3b
    # 40h: interrupt gate DPL 3; 41h: trap gate DPL 0; 43h: task gate
    mov bx, offset idt+0x40*8
    mov word ptr [bx], offset isr40
    mov word ptr [bx+2], CODE0
    mov word ptr [bx+4], 0xE600
    mov word ptr [bx+8], offset isr41
    mov word ptr [bx+10], CODE0
    mov word ptr [bx+12], 0x8700
    mov word ptr [bx+24], 0
    mov word ptr [bx+26], TSS2
    mov word ptr [bx+28], 0x8500
    # the resume address after a reset
    push es
    mov ax, 0x40
    mov es, ax
    mov word ptr es:[0x67], offset rm_back1
    mov es:[0x69], cs
    pop es
    # the PICs masked (interrupts stay off but in the tests that say)
    in al, 0x21
    mov [pic0], al
    in al, 0xA1
    mov [pic1], al
    mov al, 0xFF
    out 0x21, al
    out 0xA1, al
    cli
    lgdt [gdtr]
    lidt [idtr]
    smsw ax
    or ax, 1
    lmsw ax
    FARJMP CODE0, pm1
pm1:
    mov ax, DATA0
    mov ds, ax
    mov es, ax
    mov ss, ax
    # CPL 0, PE
    mov ax, cs
    and ax, 3
    CHK 0
    smsw ax
    and ax, 1
    CHK 1
    # extended memory: what INT 15h 87h put at 200000h
    mov ax, EXT
    mov es, ax
    mov ax, es:[0]
    CHK 0x4321
    mov word ptr es:[0x10], 0x1234
    mov ax, es:[0x10]
    CHK 0x1234
    # a word past the limit: #GP(0); a byte at it is fine
    mov ax, SMALL
    mov es, ax
    EXPECT 1f
    mov ax, es:[0xFF]
1:  mov ax, [excn]
    CHK 13
    mov ax, [exce]
    CHK 0
    EXPECT 1f
    mov al, es:[0xFF]
1:  mov ax, [excn]
    CHK 0xFFFF
    # a read-only segment written
    mov ax, RODATA
    mov es, ax
    EXPECT 1f
    mov byte ptr es:[0x200], 1
1:  mov ax, [excn]
    CHK 13
    EXPECT 1f
    mov al, es:[0x200]
1:  mov ax, [excn]
    CHK 0xFFFF
    # a selector past the GDT: #GP(sel)
    EXPECT 1f
    mov ax, 0x998
    mov es, ax
1:  mov ax, [excn]
    CHK 13
    mov ax, [exce]
    CHK 0x998
    # not present: #NP(sel)
    EXPECT 1f
    mov ax, NOTPRES
    mov es, ax
1:  mov ax, [excn]
    CHK 11
    mov ax, [exce]
    CHK NOTPRES
    # SS read-only: #GP(sel)
    EXPECT 1f
    mov ax, RODATA
    mov ss, ax
1:  mov ax, [excn]
    CHK 13
    mov ax, [exce]
    CHK RODATA
    mov ax, ss
    CHK DATA0
    # a null ES used: #GP(0)
    xor ax, ax
    mov es, ax
    EXPECT 1f
    mov ax, es:[0]
1:  mov ax, [excn]
    CHK 13
    # expand-down (limit 8000h): above is fine, at the limit #GP
    mov ax, EXPDN
    mov es, ax
    EXPECT 1f
    mov ax, es:[0x9000]
1:  mov ax, [excn]
    CHK 0xFFFF
    EXPECT 1f
    mov ax, es:[0x8000]
1:  mov ax, [excn]
    CHK 13
    mov ax, DATA0
    mov es, ax
    # an interrupt gate clears IF, a trap gate not
    sti
    int 0x41
    mov ax, [flg41]
    and ax, 0x200
    CHK 0x200
    int 0x40
    mov ax, [flg40]
    and ax, 0x200
    CHK 0
    pushf
    pop ax
    and ax, 0x200
    CHK 0x200
    cli
    # a call gate at the same level: the parameters stay on the stack
    mov [spsave], sp
    push 0x1111
    push 0x2222
    FARCALL CGATE, 0
    mov ax, [p0]
    CHK 0x2222
    mov ax, [p1]
    CHK 0x1111
    mov ax, [gcs]
    CHK CODE0
    mov ax, sp
    CHK [spsave]
    # LAR LSL VERR VERW ARPL
    mov bx, CODE0
    lar ax, bx
    CHK 0x9B00
    mov bx, SMALL
    lsl ax, bx
    CHK 0xFF
    mov bx, 0x998
    lar ax, bx
    ZFAX
    CHK 0
    mov bx, CGATE
    lar ax, bx
    CHK 0xE400
    lsl ax, bx
    ZFAX
    CHK 0
    mov bx, RODATA
    verr bx
    ZFAX
    CHK 1
    verw bx
    ZFAX
    CHK 0
    mov bx, DATA0
    verw bx
    ZFAX
    CHK 1
    mov ax, 0x10
    mov bx, 3
    arpl ax, bx
    push ax
    ZFAX
    CHK 1
    pop ax
    CHK 0x13
    arpl ax, bx
    ZFAX
    CHK 0
    # the LDT: two segments, the second 10h higher
    mov ax, LDTD
    lldt ax
    sldt ax
    CHK LDTD
    mov ax, 0x04
    mov es, ax
    mov ax, es:[ldtvar]
    CHK 0x5A5A
    mov ax, 0x0C
    mov es, ax
    mov ax, es:[ldtvar-0x10]
    CHK 0x5A5A
    mov ax, DATA0
    mov es, ax
    # TR: busy after LTR
    mov ax, TSS1
    ltr ax
    str ax
    CHK TSS1
    mov bx, TSS1
    lar ax, bx
    CHK 0x8300
    # a task switch by JMP and back; TS set
    mov bx, 0x4242
    FARJMP TSS2, 0
    mov ax, bx
    CHK 0x4242
    mov ax, [marker]
    CHK 1
    smsw ax
    and ax, 8
    CHK 8
    clts
    smsw ax
    and ax, 8
    CHK 0
    mov bx, TSS2
    lar ax, bx
    CHK 0x8100
    # through a task gate by CALL: nested (NT, back link), IRET back
    FARCALL TGATE, 0
    mov ax, [marker]
    CHK 2
    mov ax, [t2fl]
    and ax, 0x4000
    CHK 0x4000
    mov ax, [t2link]
    CHK TSS1
    pushf
    pop ax
    and ax, 0x4000
    CHK 0
    # through the IDT's task gate
    int 0x43
    mov ax, [marker]
    CHK 3
    # ESC with EM: #NM (7)
    smsw ax
    or ax, 4
    lmsw ax
    EXPECT 1f
    .byte 0xDB, 0xE3        # fninit
1:  mov ax, [excn]
    CHK 7
    smsw ax
    and ax, 0xFFFB
    lmsw ax
    # the 287 in protected mode: FSTENV keeps the instruction's offset and
    # CS's selector (TS, set by the task switches, cleared first)
    clts
    .byte 0xDB, 0xE3        # fninit
pmfld:
    .byte 0xD9, 0xE8        # fld1
    .byte 0xD9, 0x36        # fnstenv [envbuf]
    .word envbuf
    mov ax, [envbuf+6]
    mov dx, offset pmfld
    call check
    mov ax, [envbuf+8]
    CHK CODE0
    .byte 0xDB, 0xE3        # fninit
    # ---- level 3
    mov [spsave], sp
    push DATA3+3
    push R3SP
    push 0x0002
    push CODE3+3
    push offset r3
    iret
r3:
    mov ax, ds
    push ax
    mov ax, DATA3+3
    mov ds, ax
    mov es, ax
    pop ax
    CHK 0
    mov ax, cs
    and ax, 3
    CHK 3
    # DS from DPL 0: #GP(sel)
    EXPECT 1f
    mov ax, DATA0
    mov es, ax
1:  mov ax, [excn]
    CHK 13
    mov ax, [exce]
    CHK DATA0
    # a call gate to level 0: its stack, the parameters copied
    mov [r3sp], sp
    push 0x3333
    push 0x4444
    FARCALL CGATE+3, 0
    mov ax, [p0]
    CHK 0x4444
    mov ax, [p1]
    CHK 0x3333
    mov ax, [gcs]
    CHK CODE0
    mov ax, [gss]
    CHK DATA0
    mov ax, [gsp]
    CHK R0SP-12
    mov ax, sp
    CHK [r3sp]
    mov ax, cs
    and ax, 3
    CHK 3
    # INT to a DPL 3 gate
    mov word ptr [gcs], 0
    int 0x40
    mov ax, [gcs]
    CHK CODE0
    # INT to a DPL 0 gate: #GP(41h*8+2)
    EXPECT 1f
    int 0x41
1:  mov ax, [excn]
    CHK 13
    mov ax, [exce]
    CHK 0x41*8+2
    # IOPL 0: CLI IN; CPL 3: HLT LMSW
    EXPECT 1f
    cli
1:  mov ax, [excn]
    CHK 13
    EXPECT 1f
    in al, 0x60
1:  mov ax, [excn]
    CHK 13
    EXPECT 1f
    hlt
1:  mov ax, [excn]
    CHK 13
    EXPECT 1f
    lmsw ax
1:  mov ax, [excn]
    CHK 13
    # POPF at level 3 keeps IF and IOPL
    pushf
    pop ax
    or ax, 0x3200
    push ax
    popf
    pushf
    pop ax
    and ax, 0x3200
    CHK 0
    # a stack fault (expand-down, at the limit): #SS(0), on level 0's stack
    EXPECT 1f
    mov ax, EXPDN3+3
    mov ss, ax
    mov sp, 0x8004
    push ax
    push ax
1:  mov ax, DATA3+3
    mov ss, ax
    mov sp, R3SP
    mov ax, [excn]
    CHK 12
    # back to level 0 through a gate that does not return
    FARCALL JGATE+3, 0
ring0back:
    mov ax, DATA0
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, [spsave]
    mov ax, cs
    CHK CODE0
    # a double fault: #GP through a gate that is not there
    and byte ptr [idt+13*8+5], 0x7F
    EXPECT 1f
    mov ax, 0x998
    mov es, ax
1:  or byte ptr [idt+13*8+5], 0x80
    mov ax, [excn]
    CHK 8
    mov ax, [exce]
    CHK 0
    # a conforming code segment keeps CPL
    FARCALL CONF0, conf
    mov ax, [gcs]
    CHK CONF0
    # back to real mode: the 8042 resets the CPU, the BIOS resumes at 40:67
    mov al, 0x0F
    out 0x70, al
    mov al, 0x0A
    out 0x71, al
    mov al, 0xFE
    out 0x64, al
1:  hlt
    jmp 1b

rm_back1:
    mov ax, cs
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, [savesp]
    smsw ax
    and ax, 1
    CHK 0
    # again into protected mode, and back by a triple fault
    push es
    mov ax, 0x40
    mov es, ax
    mov word ptr es:[0x67], offset rm_back2
    pop es
    lgdt [gdtr]
    lidt [idtr]
    smsw ax
    or ax, 1
    lmsw ax
    FARJMP CODE0, pm2
pm2:
    mov ax, DATA0
    mov ds, ax
    mov ss, ax
    mov al, 0x0F
    out 0x70, al
    mov al, 0x0A
    out 0x71, al
    lidt [idt0]
    int 3
1:  hlt
    jmp 1b

rm_back2:
    mov ax, cs
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, [savesp]
    mov ax, 1
    CHK 1
    mov al, [pic0]
    out 0x21, al
    mov al, [pic1]
    out 0xA1, al
    sti
    call report
    mov ax, 0x4C00
    int 0x21

# ---- real mode: INT 15h, the A20 gate
rm_tests:
    mov ah, 0x88
    int 0x15
    # 3M of extended memory (pcat286), or 15M (pcat386)
    cmp ax, 0x3C00
    jne 1f
    mov ax, 0x0C00
1:
    CHK 0x0C00
    push es
    mov ah, 0xC0
    int 0x15
    mov al, es:[bx+2]
    pop es
    xor ah, ah
    CHK 0xFC
    # A20 off: FFFF:0510 is 0:0500
    push es
    xor ax, ax
    mov es, ax
    mov al, es:[0x500]
    mov [save500], al
    mov ax, 0xFFFF
    mov es, ax
    mov byte ptr es:[0x510], 0xA5
    xor ax, ax
    mov es, ax
    mov al, es:[0x500]
    xor ah, ah
    pop es
    CHK 0xA5
    # A20 on (8042 output port DFh): 100500h is its own
    mov al, 0xD1
    out 0x64, al
    mov al, 0xDF
    out 0x60, al
    push es
    xor ax, ax
    mov es, ax
    mov al, [save500]
    mov es:[0x500], al
    mov ax, 0xFFFF
    mov es, ax
    mov byte ptr es:[0x510], 0x5A
    mov al, es:[0x510]
    xor ah, ah
    pop es
    CHK 0x5A
    push es
    xor ax, ax
    mov es, ax
    mov al, es:[0x500]
    pop es
    cmp al, [save500]
    mov ax, 0
    jne 1f
    mov ax, 1
1:  CHK 1
    # INT 15h 87h: 4 words to 200000h and back
    mov ax, cs
    mov dx, ax
    shr dx, 12
    shl ax, 4
    add ax, offset mvsrc
    adc dl, 0
    mov [mvgdt+0x12], ax
    mov [mvgdt+0x14], dl
    mov word ptr [mvgdt+0x1A], 0
    mov byte ptr [mvgdt+0x1C], 0x20
    mov si, offset mvgdt
    push es
    push ds
    pop es
    mov cx, 4
    mov ah, 0x87
    int 0x15
    pop es
    mov al, ah
    xor ah, ah
    CHK 0
    mov ax, cs
    mov dx, ax
    shr dx, 12
    shl ax, 4
    add ax, offset mvdst
    adc dl, 0
    mov word ptr [mvgdt+0x12], 0
    mov byte ptr [mvgdt+0x14], 0x20
    mov [mvgdt+0x1A], ax
    mov [mvgdt+0x1C], dl
    mov si, offset mvgdt
    push es
    push ds
    pop es
    mov cx, 4
    mov ah, 0x87
    int 0x15
    pop es
    mov ax, [mvdst+6]
    CHK 0x8765
    ret

# ---- level 0 code the tests reach
isr40:
    push ax
    pushf
    pop ax
    mov [flg40], ax
    mov [gcs], cs
    pop ax
    iret
isr41:
    push ax
    pushf
    pop ax
    mov [flg41], ax
    pop ax
    iret
gate_target:
    push bp
    mov bp, sp
    push ds
    push ax
    mov ax, DATA0
    mov ds, ax
    mov ax, [bp+6]
    mov [p0], ax
    mov ax, [bp+8]
    mov [p1], ax
    mov [gcs], cs
    mov [gss], ss
    lea ax, [bp+2]
    mov [gsp], ax
    pop ax
    pop ds
    pop bp
    retf 4
jgate_target:
    jmp ring0back
conf:
    mov [gcs], cs
    retf
# the second task: one entry for each way the tests come
task2:
    mov word ptr [marker], 1
    FARJMP TSS1, 0
    mov word ptr [marker], 2
    pushf
    pop ax
    mov [t2fl], ax
    mov ax, [tss2]
    mov [t2link], ax
    iret
    mov word ptr [marker], 3
    iret

# the exceptions: the number (and the error code, or FFFFh) recorded; on
# at [resume]
.macro EXC n
exc\n:
  .if (\n == 8) || ((\n >= 10) && (\n <= 13))
    push \n
  .else
    push 0xFFFF
    push \n
  .endif
    jmp exc_common
.endm
.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
  EXC \n
.endr
exc_common:
    push bp
    mov bp, sp
    push ax
    push ds
    mov ax, DATA0
    mov ds, ax
    mov ax, [bp+2]
    mov [excn], ax
    mov ax, [bp+4]
    mov [exce], ax
    mov ax, [resume]
    mov [bp+6], ax
    pop ds
    pop ax
    pop bp
    add sp, 4
    iret

# ax == dx? else a line in the report
check:
    inc word ptr [tno]
    cmp ax, dx
    jne 1f
    ret
1:  push di
    push ax
    inc word ptr [fails]
    mov di, [outp]
    mov si, offset s_test
    call puts
    mov ax, [tno]
    call puthex
    mov si, offset s_got
    call puts
    pop ax
    call puthex
    mov si, offset s_want
    call puts
    mov ax, dx
    call puthex
    mov byte ptr [di], 13
    mov byte ptr [di+1], 10
    add di, 2
    mov [outp], di
    pop di
    ret
puts:
    mov al, [si]
    cmp al, 0
    je 1f
    mov [di], al
    inc si
    inc di
    jmp puts
1:  ret
puthex:
    mov cx, 4
1:  rol ax, 4
    push ax
    and al, 15
    add al, '0'
    cmp al, '9'
    jbe 2f
    add al, 7
2:  mov [di], al
    inc di
    pop ax
    loop 1b
    ret
report:
    mov di, [outp]
    mov si, offset s_done
    call puts
    mov ax, [tno]
    call puthex
    mov si, offset s_fails
    call puts
    mov ax, [fails]
    call puthex
    mov byte ptr [di], 13
    mov byte ptr [di+1], 10
    add di, 2
    mov cx, di
    sub cx, offset outbuf
    mov dx, offset outbuf
    mov bx, 1
    mov ah, 0x40
    int 0x21
    ret

s_test: .asciz "check "
s_got: .asciz ": got "
s_want: .asciz " want "
s_done: .asciz "PMTEST checks "
s_fails: .asciz ", failed "


.align 2
savesp: .word 0
spsave: .word 0
r3sp: .word 0
tno: .word 0
fails: .word 0
outp: .word outbuf
excn: .word 0
exce: .word 0
resume: .word 0
flg40: .word 0
flg41: .word 0
p0: .word 0
p1: .word 0
gcs: .word 0
gss: .word 0
gsp: .word 0
marker: .word 0
t2fl: .word 0
t2link: .word 0
ldtvar: .word 0x5A5A
save500: .byte 0
pic0: .byte 0
pic1: .byte 0
.align 2
mvsrc: .word 0x4321, 0x5678, 0x9ABC, 0x8765
mvdst: .word 0, 0, 0, 0
mvgdt:
  .word 0,0,0,0, 0,0,0,0
  .word 0xFFFF, 0, 0x9300, 0
  .word 0xFFFF, 0, 0x9300, 0
  .word 0,0,0,0, 0,0,0,0

gdtr: .word gdt_end-gdt-1
gdtb: .word gdt
      .word 0
idtr: .word 0x44*8-1
idtb: .word idt
      .word 0
idt0: .word 0, 0, 0

.align 8
gdt:
  .word 0, 0, 0, 0
g_code0:   .word 0xFFFF, 0, 0x9A00, 0
g_data0:   .word 0xFFFF, 0, 0x9200, 0
g_video:   .word 0x0FFF, 0x8000, 0x920B, 0
g_ext:     .word 0xFFFF, 0, 0x9220, 0
g_rodata:  .word 0xFFFF, 0, 0x9000, 0
g_small:   .word 0x00FF, 0, 0x9200, 0
g_notpres: .word 0xFFFF, 0, 0x1200, 0
g_code3:   .word 0xFFFF, 0, 0xFA00, 0
g_data3:   .word 0xFFFF, 0, 0xF200, 0
g_cgate:   .word gate_target, CODE0, 0xE402, 0
g_tss1:    .word 43, tss1, 0x8100, 0
g_tss2:    .word 43, tss2, 0x8100, 0
g_ldt:     .word 15, ldt, 0x8200, 0
g_expdn:   .word 0x8000, 0, 0x9600, 0
g_tgate:   .word 0, TSS2, 0x8500, 0
g_jgate:   .word jgate_target, CODE0, 0xE400, 0
g_expdn3:  .word 0x8000, 0, 0xF600, 0
g_conf0:   .word 0xFFFF, 0, 0x9E00, 0
gdt_end:

ldt:
  .word 0xFFFF, 0, 0x9200, 0
  .word 0xFFFF, 0x10, 0x9200, 0

# the descriptors (and tables) whose base is in the program
relocs:
  .word g_code0, g_data0, g_rodata, g_small, g_notpres, g_code3, g_data3
  .word g_tss1, g_tss2, g_ldt, g_expdn, g_expdn3, g_conf0, gdtr, idtr
  .word ldt, ldt+8
  .word 0

excs:
  .word exc0,exc1,exc2,exc3,exc4,exc5,exc6,exc7,exc8,exc9,exc10,exc11,exc12,exc13,exc14,exc15
  .word exc16,exc17,exc18,exc19,exc20,exc21,exc22,exc23,exc24,exc25,exc26,exc27,exc28,exc29,exc30,exc31

tss1:
  .word 0, R0SP, DATA0, 0, 0, 0, 0
  .word 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .word 0, 0, 0, 0, 0
tss2:
  .word 0, 0, 0, 0, 0, 0, 0
  .word task2, 0x0002, 0, 0, 0, 0, T2SP, 0, 0, 0
  .word DATA0, CODE0, DATA0, DATA0, 0

idt: .space 0x44*8
envbuf: .space 14
outbuf: .space 2048
