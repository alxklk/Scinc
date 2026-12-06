# pm386.s - tests of the 386's own protected mode, as a DOS .COM program:
# 32 bit code and stack segments, 4G segments (the G bit), 32 bit gates
# and exceptions, ring 3 through a 386 TSS (with its I/O permission
# bitmap) and a 386 call gate with parameters, 386 task switches, paging
# (translation, the accessed and dirty bits, page faults with CR2 and
# their error codes, the TLB), virtual 8086 mode, and back to real mode by
# clearing CR0.PE. Prints the checks that fail, and the count.
#
#   as --32 -o pm386.o pm386.s
#   ld -m elf_i386 -Ttext=0x100 -e _start --oformat binary -o PM386.COM pm386.o
.intel_syntax noprefix
.arch i386
.text
.globl _start

# check: eax == want (in 32 bit code)
.macro CHK want
  mov edx, \want
  call check
.endm
# an exception is expected; it goes on at \label
.macro EXPECT label
  mov dword ptr [excn], 0xFFFFFFFF
  mov dword ptr [exce], 0xFFFFFFFF
  mov dword ptr [resume], offset \label
.endm

.equ CODE16, 0x08
.equ DATA16, 0x10
.equ CODE32, 0x18
.equ DATA32, 0x20
.equ FLAT4G, 0x28
.equ SMALL, 0x30
.equ CODE3, 0x3B
.equ DATA3, 0x43
.equ TSSA, 0x48
.equ TSSB, 0x50
.equ CGATE, 0x5B
.equ FLAT4G3, 0x63
.equ GLIM, 0x68

.equ R0SP, 0xF800
.equ R3SP, 0xF000
.equ TBSP, 0xE800
.equ V86SP, 0xE000
.equ PGBUF, 0x8000

.code16
_start:
    mov [savesp], sp
    cld
    mov [rmseg], cs
    mov [rmjmp+2], cs
    # the program's linear address; the descriptors' bases + it
    xor eax, eax
    mov ax, cs
    shl eax, 4
    mov [progbase], eax
    mov dx, ax
    shr eax, 16
    mov si, offset relocs
1:  mov bx, [si]
    cmp bx, 0
    je 2f
    add [bx+2], dx
    adc [bx+4], al
    add si, 2
    jmp 1b
2:  mov eax, [progbase]
    add [gdtb], eax
    add [idtb], eax
    # the IDT: 32 bit interrupt gates to the exception stubs
    mov bx, offset idt
    mov si, offset excs
    mov cx, 32
3:  mov di, [si]
    mov [bx], di
    mov word ptr [bx+2], CODE32
    mov word ptr [bx+4], 0x8E00
    mov word ptr [bx+6], 0
    add bx, 8
    add si, 2
    loop 3b
    # 40h: a 32 bit interrupt gate DPL 3 (ring 3 back to 0); 41h: a 32 bit
    # trap gate DPL 0
    mov bx, offset idt+0x40*8
    mov word ptr [bx], offset isr40
    mov word ptr [bx+2], CODE32
    mov word ptr [bx+4], 0xEE00
    mov word ptr [bx+8], offset isr41
    mov word ptr [bx+10], CODE32
    mov word ptr [bx+12], 0x8F00
    # the PICs masked
    in al, 0x21
    mov [pic0], al
    in al, 0xA1
    mov [pic1], al
    mov al, 0xFF
    out 0x21, al
    out 0xA1, al
    cli
    # A20 on (8042 output port DFh)
    mov al, 0xD1
    out 0x64, al
    mov al, 0xDF
    out 0x60, al
    lgdt [gdtr]
    lidt [idtr]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    # to 32 bit code
    .byte 0x66, 0xEA
    .long pm32
    .word CODE32

.code32
pm32:
    mov ax, DATA32
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov esp, R0SP
    xor ax, ax
    mov fs, ax
    mov gs, ax
    # CPL 0; a 32 bit stack
    mov ax, cs
    and eax, 3
    CHK 0
    mov ebx, esp
    push 0x12345678
    mov eax, ebx
    sub eax, esp
    CHK 4
    pop eax
    CHK 0x12345678
    # 32 bit addresses: base + index*4 + displacement
    mov ebx, offset tbl
    mov ecx, 2
    mov eax, [ebx+ecx*4+4]
    CHK 0x33333333
    # the flat 4G segment: the program's bytes at their linear address
    mov ax, FLAT4G
    mov es, ax
    mov ebx, [progbase]
    mov eax, es:[ebx+tbl+4]
    CHK 0x11111111
    # extended memory at 200000h (A20 doesn't matter: bit 20 is 0)
    mov dword ptr es:[0x200000], 0xCAFEBABE
    mov dword ptr es:[0x201000], 0x0BADF00D
    mov eax, es:[0x200000]
    CHK 0xCAFEBABE
    # a dword across the limit (FFh): #GP(0)
    mov ax, SMALL
    mov es, ax
    EXPECT 1f
    mov eax, es:[0xFD]
1:  mov eax, [excn]
    CHK 13
    mov eax, [exce]
    CHK 0
    EXPECT 1f
    mov eax, es:[0xFC]
1:  mov eax, [excn]
    CHK 0xFFFFFFFF
    # G: a limit of Fh pages is FFFFh
    mov ax, GLIM
    mov es, ax
    EXPECT 1f
    mov al, es:[0xFFFF]
1:  mov eax, [excn]
    CHK 0xFFFFFFFF
    EXPECT 1f
    mov al, es:[0x10000]
1:  mov eax, [excn]
    CHK 13
    mov ax, DATA32
    mov es, ax
    # LSL of a 4G segment; LAR of the 32 bit code (D set)
    mov ebx, FLAT4G
    lsl eax, ebx
    CHK 0xFFFFFFFF
    mov ebx, CODE32
    lar eax, ebx
    CHK 0x00409B00
    # a 32 bit trap gate: IF stays, the flags pushed as a dword
    sti
    int 0x41
    mov eax, [flg41]
    and eax, 0x200
    CHK 0x200
    mov eax, [cs41]
    CHK CODE32
    cli
    # the debug registers and CR2
    mov eax, 0x1234
    mov dr0, eax
    xor eax, eax
    mov eax, dr0
    CHK 0x1234
    # an undefined opcode: #UD
    EXPECT 1f
    .byte 0x0F, 0xFF
1:  mov eax, [excn]
    CHK 6
    # ---- 386 task switches
    mov ax, TSSA
    ltr ax
    mov ebx, TSSA
    lar eax, ebx
    and eax, 0xFF00
    CHK 0x8B00
    mov ebx, 0x12345678
    .byte 0xEA
    .long 0
    .word TSSB
    mov eax, ebx
    CHK 0x12345678
    mov eax, [tmark]
    CHK 1
    mov eax, [tbebx]
    CHK 0xB0B0B0B0
    mov eax, cr0
    and eax, 8
    CHK 8
    clts
    # by CALL: nested (NT, the back link), IRETD back
    .byte 0x9A
    .long 0
    .word TSSB
    mov eax, [tmark]
    CHK 2
    mov eax, [tbfl]
    and eax, 0x4000
    CHK 0x4000
    mov eax, [tssb]
    and eax, 0xFFFF
    CHK TSSA
    clts
    # ---- ring 3: through IRETD; back by INT 40h (the TSS's ESP0)
    mov [r0esp], esp
    push DATA3
    push R3SP
    push 0x0002
    push CODE3
    push offset ring3
    iretd
r3back:
    mov eax, [r3cs]
    CHK CODE3
    mov eax, [r3ss]
    CHK DATA3
    mov eax, [r3esp]
    CHK R3SP
    mov eax, [r3n]
    CHK 0x55AA
    # ---- paging: the tables in the program's buffer, 4K aligned
    mov ax, FLAT4G
    mov es, ax
    mov eax, [progbase]
    add eax, PGBUF+4095
    and eax, 0xFFFFF000
    mov [pd], eax
    mov edi, eax
    # PD: PT0 and PT1
    lea ebx, [eax+0x1007]
    mov es:[edi], ebx
    lea ebx, [eax+0x2007]
    mov es:[edi+4], ebx
    mov ecx, 2
1:  mov dword ptr es:[edi+ecx*4], 0
    inc ecx
    cmp ecx, 1024
    jb 1b
    # PT0: 0-4M as they are; PT1: 400000h is 200000h, 401000h not present,
    # 402000h the user's read-only 201000h, 403000h the supervisor's
    add edi, 0x1000
    xor ecx, ecx
1:  mov eax, ecx
    shl eax, 12
    or eax, 7
    mov es:[edi+ecx*4], eax
    inc ecx
    cmp ecx, 1024
    jb 1b
    add edi, 0x1000
    mov [pt1], edi
    xor ecx, ecx
1:  mov dword ptr es:[edi+ecx*4], 0
    inc ecx
    cmp ecx, 1024
    jb 1b
    mov dword ptr es:[edi], 0x200007
    mov dword ptr es:[edi+8], 0x201005
    mov dword ptr es:[edi+12], 0x200003
    mov eax, [pd]
    mov cr3, eax
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax
    jmp 1f
1:  mov eax, es:[0x400000]
    CHK 0xCAFEBABE
    # the program still runs (identity) and its data is where it was
    mov eax, [tbl+4]
    CHK 0x11111111
    # accessed, not dirty; dirty after a write
    mov edi, [pt1]
    mov eax, es:[edi]
    and eax, 0x60
    CHK 0x20
    mov dword ptr es:[0x400004], 1
    mov eax, es:[edi]
    and eax, 0x60
    CHK 0x60
    # not present: #PF, error code 0 (read) or 2 (write), CR2
    EXPECT 1f
    mov eax, es:[0x401000]
1:  mov eax, [excn]
    CHK 14
    mov eax, [exce]
    CHK 0
    mov eax, [ecr2]
    CHK 0x401000
    EXPECT 1f
    mov dword ptr es:[0x401008], 0
1:  mov eax, [exce]
    CHK 2
    mov eax, [ecr2]
    CHK 0x401008
    # the supervisor writes a read-only page (the 386 lets it)
    EXPECT 1f
    mov dword ptr es:[0x402010], 0x77
1:  mov eax, [excn]
    CHK 0xFFFFFFFF
    mov eax, es:[0x201010]
    CHK 0x77
    # the TLB: a changed entry counts after CR3 is loaded again
    mov dword ptr es:[edi], 0x201007
    mov eax, es:[0x400000]
    CHK 0xCAFEBABE
    mov eax, cr3
    mov cr3, eax
    mov eax, es:[0x400000]
    CHK 0x0BADF00D
    mov dword ptr es:[edi], 0x200007
    mov eax, cr3
    mov cr3, eax
    # ring 3 and the pages: the user's read-only page read, written; the
    # supervisor's read
    mov [r0esp], esp
    push DATA3
    push R3SP
    push 0x0002
    push CODE3
    push offset ring3pg
    iretd
r3pgback:
    mov eax, [pf1]
    CHK 0x77
    mov eax, [pf2]
    CHK 0x0E0007
    mov eax, [pf3]
    CHK 0x0E0005
    mov eax, [ecr2]
    CHK 0x403000
    # ---- virtual 8086 mode (IOPL 0): INT, PUSHF, CLI fault (#GP 0), the
    # bitmap decides IN; back from it through the #GP handler
    mov [r0esp], esp
    mov byte ptr [v86exit], 0
    movzx eax, word ptr [rmseg]
    push eax
    push eax
    push eax
    push eax
    push eax
    push V86SP
    push 0x20002
    push eax
    push offset v86code
    iretd
v86back:
    mov ax, DATA32
    mov ds, ax
    mov es, ax
    mov eax, [v86m]
    CHK 0x1234
    mov eax, [v86r1]
    CHK 0x000D
    mov eax, [excfl]
    and eax, 0x20000
    CHK 0x20000
    mov eax, [v86r2]
    CHK 0x000D
    mov eax, [v86r3]
    CHK 0xFFFF
    mov eax, [v86r4]
    CHK 0x000D
    mov eax, [v86r5]
    CHK 0x000D
    mov eax, [v86ds]
    movzx edx, word ptr [rmseg]
    call check
    # paging off; to real mode through a 16 bit segment
    mov eax, cr0
    and eax, 0x7FFFFFFF
    mov cr0, eax
    jmp 1f
1:  .byte 0xEA
    .long rm16
    .word CODE16

.code16
rm16:
    mov ax, DATA16
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax
    mov eax, cr0
    and eax, 0x7FFFFFFE
    mov cr0, eax
    # jmp far [rmjmp]
    .byte 0xFF, 0x2E
    .word rmjmp
rmback:
    mov ax, cs
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, [savesp]
    lidt [rmidt]
    # A20 off again (output port DDh), as DOS had it
    mov al, 0xD1
    out 0x64, al
    mov al, 0xDD
    out 0x60, al
    mov al, [pic0]
    out 0x21, al
    mov al, [pic1]
    out 0xA1, al
    sti
    call report
    mov ax, 0x4C00
    int 0x21

# ---- virtual 8086 mode code (CS, DS, SS: the program's segment)
v86code:
    mov word ptr [v86m], 0x1234
    mov [v86ds], ds
    mov dword ptr [resume], offset 1f
    int 0x21
1:  mov eax, [excn]
    mov [v86r1], eax
    mov dword ptr [resume], offset 1f
    pushf
1:  mov eax, [excn]
    mov [v86r2], eax
    # port 80h: allowed by the bitmap
    mov dword ptr [excn], 0xFFFF
    in al, 0x80
    mov eax, [excn]
    mov [v86r3], eax
    # port 81h: not
    mov dword ptr [resume], offset 1f
    in al, 0x81
1:  mov eax, [excn]
    mov [v86r4], eax
    mov dword ptr [resume], offset 1f
    cli
1:  mov eax, [excn]
    mov [v86r5], eax
    mov byte ptr [v86exit], 1
    int 0x21

.code32
# ---- ring 3 code
ring3:
    mov ax, DATA3
    mov ds, ax
    mov es, ax
    mov ax, cs
    and eax, 3
    CHK 3
    # I/O: port 80h allowed by the bitmap, 81h not (IOPL 0)
    EXPECT 1f
    in al, 0x80
1:  mov eax, [excn]
    CHK 0xFFFFFFFF
    EXPECT 1f
    in al, 0x81
1:  mov eax, [excn]
    CHK 13
    # CLI, HLT, a ring 0 data segment: #GP
    EXPECT 1f
    cli
1:  mov eax, [excn]
    CHK 13
    EXPECT 1f
    mov ax, DATA32
    mov es, ax
1:  mov eax, [excn]
    CHK 13
    mov eax, [exce]
    CHK DATA32
    # a 386 call gate to ring 0 with two dword parameters
    mov ebx, esp
    push 0x22222222
    push 0x11111111
    .byte 0x9A
    .long 0
    .word CGATE
    mov eax, esp
    sub eax, ebx
    CHK 0
    mov eax, [gp0]
    CHK 0x11111111
    mov eax, [gp1]
    CHK 0x22222222
    mov eax, [gcs]
    CHK 3
    mov eax, [gss]
    CHK DATA3
    mov eax, [gcpl]
    CHK 0
    mov dword ptr [r3n], 0x55AA
    int 0x40

ring3pg:
    mov ax, DATA3
    mov ds, ax
    mov ax, FLAT4G3
    mov es, ax
    mov eax, es:[0x402010]
    mov [pf1], eax
    EXPECT 1f
    mov dword ptr es:[0x402010], 0
1:  mov eax, [excn]
    shl eax, 16
    or eax, [exce]
    mov [pf2], eax
    EXPECT 1f
    mov eax, es:[0x403000]
1:  mov eax, [excn]
    shl eax, 16
    or eax, [exce]
    mov [pf3], eax
    mov dword ptr [r3n], 0x66BB
    int 0x40

# ---- ring 0 code the tests reach
# INT 40h from ring 3: the frame (EIP CS EFLAGS ESP SS) noted, back to the
# ring 0 tests
isr40:
    mov ax, DATA32
    mov ds, ax
    mov eax, [esp+4]
    mov [r3cs], eax
    mov eax, [esp+12]
    mov [r3esp], eax
    mov eax, [esp+16]
    mov [r3ss], eax
    mov ax, DATA32
    mov es, ax
    mov esp, [r0esp]
    cmp dword ptr [r3n], 0x66BB
    je r3pgback
    jmp r3back
isr41:
    push eax
    mov eax, [esp+12]
    mov [flg41], eax
    mov eax, [esp+8]
    mov [cs41], eax
    pop eax
    iretd
# the call gate's: [esp] EIP, CS, the parameters, ESP, SS
gate_target:
    push ds
    push eax
    mov ax, DATA32
    mov ds, ax
    mov eax, [esp+16]
    mov [gp0], eax
    mov eax, [esp+20]
    mov [gp1], eax
    mov eax, [esp+12]
    and eax, 3
    mov [gcs], eax
    mov eax, [esp+28]
    mov [gss], eax
    mov ax, cs
    and eax, 3
    mov [gcpl], eax
    pop eax
    pop ds
    retf 8
# the second task: one entry for each way the tests come
task_b:
    mov [tbebx], ebx
    mov dword ptr [tmark], 1
    .byte 0xEA
    .long 0
    .word TSSA
    mov dword ptr [tmark], 2
    pushfd
    pop eax
    mov [tbfl], eax
    iretd

# the exceptions: the number, the error code (or FFFFFFFFh), CR2 and the
# flags recorded; on at [resume] (back from virtual 8086 mode when it ends)
.macro EXC n
exc\n:
  .if (\n == 8) || ((\n >= 10) && (\n <= 14)) || (\n == 17)
    push \n
  .else
    push 0xFFFFFFFF
    push \n
  .endif
    jmp exc_common
.endm
.irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
  EXC \n
.endr
exc_common:
    push ebp
    mov ebp, esp
    push eax
    push ds
    mov ax, DATA32
    mov ds, ax
    mov eax, [ebp+4]
    mov [excn], eax
    mov eax, [ebp+8]
    mov [exce], eax
    mov eax, cr2
    mov [ecr2], eax
    mov eax, [ebp+20]
    mov [excfl], eax
    cmp byte ptr [v86exit], 0
    jne 1f
    mov eax, [resume]
    mov [ebp+12], eax
    pop ds
    pop eax
    pop ebp
    add esp, 8
    iretd
1:  mov ax, DATA32
    mov ss, ax
    mov esp, [r0esp]
    jmp v86back

# eax == edx? else a line in the report
check:
    inc dword ptr [tno]
    cmp eax, edx
    jne 1f
    ret
1:  push edi
    push esi
    push ecx
    push eax
    inc dword ptr [fails]
    mov edi, [outp]
    mov esi, offset s_test
    call puts
    mov eax, [tno]
    mov ecx, 4
    call puthex
    mov esi, offset s_got
    call puts
    pop eax
    mov ecx, 8
    call puthex
    mov esi, offset s_want
    call puts
    mov eax, edx
    mov ecx, 8
    call puthex
    mov byte ptr [edi], 13
    mov byte ptr [edi+1], 10
    add edi, 2
    mov [outp], edi
    pop ecx
    pop esi
    pop edi
    ret
puts:
    mov al, [esi]
    cmp al, 0
    je 1f
    mov [edi], al
    inc esi
    inc edi
    jmp puts
1:  ret
# eax's last ecx hex digits
puthex:
    push edx
    mov edx, ecx
    shl edx, 2
    neg edx
    add edx, 32
    push ecx
    mov ecx, edx
    rol eax, cl
    pop ecx
    pop edx
1:  rol eax, 4
    push eax
    and al, 15
    add al, '0'
    cmp al, '9'
    jbe 2f
    add al, 7
2:  mov [edi], al
    inc edi
    pop eax
    loop 1b
    ret

.code16
report:
    mov di, [outp]
    mov si, offset s_done
    call puts16
    mov ax, [tno]
    call puthex16
    mov si, offset s_fails
    call puts16
    mov ax, [fails]
    call puthex16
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
puts16:
    mov al, [si]
    cmp al, 0
    je 1f
    mov [di], al
    inc si
    inc di
    jmp puts16
1:  ret
puthex16:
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

s_test: .asciz "check "
s_got: .asciz ": got "
s_want: .asciz " want "
s_done: .asciz "PM386 checks "
s_fails: .asciz ", failed "

.align 4
savesp: .word 0
rmseg: .word 0
rmjmp: .word rmback, 0
rmidt: .word 0x3FF
       .long 0
.align 4
progbase: .long 0
tno: .long 0
fails: .long 0
outp: .long outbuf
excn: .long 0
exce: .long 0
ecr2: .long 0
excfl: .long 0
resume: .long 0
flg41: .long 0
cs41: .long 0
r0esp: .long 0
r3cs: .long 0
r3ss: .long 0
r3esp: .long 0
r3n: .long 0
gp0: .long 0
gp1: .long 0
gcs: .long 0
gss: .long 0
gcpl: .long 0
tmark: .long 0
tbebx: .long 0
tbfl: .long 0
pd: .long 0
pt1: .long 0
pf1: .long 0
pf2: .long 0
pf3: .long 0
v86m: .long 0
v86ds: .long 0
v86r1: .long 0
v86r2: .long 0
v86r3: .long 0
v86r4: .long 0
v86r5: .long 0
v86exit: .byte 0
pic0: .byte 0
pic1: .byte 0
.align 4
tbl: .long 0x00000000, 0x11111111, 0x22222222, 0x33333333

gdtr: .word gdt_end-gdt-1
gdtb: .long gdt
idtr: .word 0x42*8-1
idtb: .long idt

.align 8
gdt:
  .word 0, 0, 0, 0
g_code16:  .word 0xFFFF, 0, 0x9A00, 0
g_data16:  .word 0xFFFF, 0, 0x9200, 0
g_code32:  .word 0xFFFF, 0, 0x9A00, 0x0040
g_data32:  .word 0xFFFF, 0, 0x9200, 0x0040
g_flat:    .word 0xFFFF, 0, 0x9200, 0x00CF
g_small:   .word 0x00FF, 0, 0x9200, 0x0040
g_code3:   .word 0xFFFF, 0, 0xFA00, 0x0040
g_data3:   .word 0xFFFF, 0, 0xF200, 0x0040
g_tssa:    .word tssa_end-tssa-1, tssa, 0x8900, 0
g_tssb:    .word 0x67, tssb, 0x8900, 0
g_cgate:   .word gate_target, CODE32, 0xEC02, 0
g_flat3:   .word 0xFFFF, 0, 0xF200, 0x00CF
g_glim:    .word 0x000F, 0, 0x9200, 0x0080
gdt_end:

# the descriptors whose base is in the program
relocs:
  .word g_code16, g_data16, g_code32, g_data32, g_small, g_code3, g_data3
  .word g_tssa, g_tssb, 0

excs:
  .word exc0,exc1,exc2,exc3,exc4,exc5,exc6,exc7,exc8,exc9,exc10,exc11,exc12,exc13,exc14,exc15
  .word exc16,exc17,exc18,exc19,exc20,exc21,exc22,exc23,exc24,exc25,exc26,exc27,exc28,exc29,exc30,exc31

# the first task's TSS (ESP0, SS0; the I/O bitmap: port 80h allowed)
.align 4
tssa:
  .long 0, R0SP, DATA32, 0, 0, 0, 0, 0
  .long 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
  .long 0, 0, 0, 0, 0, 0, 0
  .word 0, 0x68
  .byte 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
  .byte 0xFE,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
  .byte 0xFF
tssa_end:
# the second's: EIP task_b, its stack, EBX
.align 4
tssb:
  .long 0, 0, 0, 0, 0, 0, 0, 0
  .long task_b, 0x0002, 0, 0, 0, 0xB0B0B0B0, TBSP, 0, 0, 0
  .long DATA32, CODE32, DATA32, DATA32, 0, 0, 0
  .word 0, 0x68

.align 8
idt:
  .fill 0x42*8, 1, 0
outbuf:
