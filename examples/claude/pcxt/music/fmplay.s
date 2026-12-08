# fmplay.s - FMPLAY.COM: plays an .FM file (gen_music.py's: OPL register
# writes and the time between them) on an AdLib or Sound Blaster's FM chip
# at 388h, OPL2 or OPL3. Any key stops it.
#   FMPLAY LANTERN.FM
# It finds the chip as AdLib's programs do (its timer 1 sets status bits
# 7 and 6) and an OPL3 by its status (bits 2 and 1 clear). The time: the
# PC's timer at the file's rate (700 Hz), its INT 8 handler counting
# ticks; the BIOS's own INT 8 still gets 18.2 a second.
    .code16
    .arch i8086
    .text
    .globl _start
_start:
    cld
    mov $0x81,%si               # the file name from the command line
    mov $fname,%di
1:  lodsb
    cmp $' ',%al
    je 1b
    cmp $9,%al
    je 1b
2:  cmp $13,%al
    je 3f
    cmp $' ',%al
    je 3f
    stosb
    lodsb
    jmp 2b
3:  movb $0,(%di)
    cmp $fname,%di
    jne havename
    mov $usage,%dx
    jmp fail

havename:
    mov $0x4A,%ah               # keep 64K for the program
    mov $0x1000,%bx
    int $0x21
    mov $0x48,%ah               # and 64K for the song
    mov $0x1000,%bx
    int $0x21
    jnc 1f
    mov $nomem,%dx
    jmp fail
1:  mov %ax,songseg
    mov $0x3D00,%ax
    mov $fname,%dx
    int $0x21
    jnc 1f
    mov $noopen,%dx
    jmp fail
1:  mov %ax,%bx
    push %ds
    mov songseg,%ds
    xor %dx,%dx
    mov $0xFFF0,%cx
    mov $0x3F,%ah
    int $0x21
    pop %ds
    pushf
    push %ax
    mov $0x3E,%ah
    int $0x21
    pop %ax
    popf
    jc badfile
    sub $32,%ax
    jb badfile
    shr %ax
    shr %ax
    mov %ax,nevents
    mov songseg,%es
    cmpw $0x4353,%es:0          # "SCFM"
    jne badfile
    cmpw $0x4D46,%es:2
    jne badfile
    mov %es:6,%ax
    mov %ax,rate
    push %ds
    pop %es

    call detect
    jnc 1f
    mov $noopl,%dx
    jmp fail
1:  push %ds
    mov songseg,%ds
    mov 5,%al
    pop %ds
    test $1,%al
    jz 2f
    cmpb $0,opl3
    jne 2f
    mov $needopl3,%dx
    jmp fail
2:  mov $playing,%dx
    mov $9,%ah
    int $0x21
    mov $chip2,%dx
    cmpb $0,opl3
    je 3f
    mov $chip3,%dx
3:  mov $9,%ah
    int $0x21
    push %ds
    mov songseg,%ds
    mov $8,%dx                  # the title
    mov $9,%ah
    int $0x21
    pop %ds
    mov $crlf,%dx
    mov $9,%ah
    int $0x21

    call silence
    # the timer: INT 8 ours, the PIT at 1193182/rate
    mov $0x3508,%ax
    int $0x21
    mov %bx,old8
    mov %es,old8+2
    push %ds
    pop %es
    mov $0x2508,%ax
    mov $tick,%dx
    int $0x21
    mov $0x0012,%dx             # 1193182 = 12:34DE
    mov $0x34DE,%ax
    divw rate
    mov %ax,divisor
    cli
    mov $0x36,%al
    out %al,$0x43
    mov divisor,%al
    out %al,$0x40
    mov divisor+1,%al
    out %al,$0x40
    sti

    # the events
    mov songseg,%es
    mov $32,%si
    mov nevents,%cx
    movw $0,target
next:
    jcxz done
    mov %es:(%si),%al           # the register
    mov %es:1(%si),%ah          # its value
    mov %es:2(%si),%bx          # the wait, the bank
    add $4,%si
    mov $0x388,%dx
    test $0x8000,%bx
    jz 1f
    mov $0x38A,%dx
1:  call oplw
    and $0x7FFF,%bx
    add %bx,target
wait:
    mov ticks,%ax
    sub target,%ax
    jns 2f                      # the time has come
    push %cx
    mov $1,%ah
    int $0x16
    pop %cx
    jz wait
    xor %ah,%ah                 # a key: take it and stop
    int $0x16
    jmp done
2:  dec %cx
    jmp next

done:
    cli
    mov $0x36,%al               # the PIT back at 18.2 Hz
    out %al,$0x43
    xor %al,%al
    out %al,$0x40
    out %al,$0x40
    sti
    push %ds
    lds old8,%dx
    mov $0x2508,%ax
    int $0x21
    pop %ds
    push %ds
    pop %es
    call silence
    mov $0x4C00,%ax
    int $0x21

badfile:
    mov $notfm,%dx
fail:
    push %ds
    pop %es
    mov $9,%ah
    int $0x21
    mov $0x4C01,%ax
    int $0x21

# INT 8: a tick; the BIOS's handler each time 65536 counts have passed
tick:
    push %ax
    incw %cs:ticks
    mov %cs:divisor,%ax
    add %ax,%cs:acc
    jc 1f
    mov $0x20,%al
    out %al,$0x20
    pop %ax
    iret
1:  pop %ax
    ljmp *%cs:old8

# a register write: AL the register, AH the value, DX 388h or 38Ah
oplw:
    push %ax
    push %cx
    out %al,%dx
    mov $6,%cx
1:  in %dx,%al
    loop 1b
    inc %dx
    mov %ah,%al
    out %al,%dx
    dec %dx
    mov $35,%cx
2:  in %dx,%al
    loop 2b
    pop %cx
    pop %ax
    ret

# the chip found: CF clear; opl3 set for an OPL3
detect:
    mov $0x388,%dx
    mov $0x6004,%ax             # reset the timers
    call oplw
    mov $0x8004,%ax
    call oplw
    in %dx,%al
    mov %al,%bl
    mov $0xFF02,%ax             # timer 1 at FFh, started
    call oplw
    mov $0x2104,%ax
    call oplw
    mov $400,%cx                # more than 80 microseconds
1:  in %dx,%al
    loop 1b
    mov %al,%bh
    mov $0x6004,%ax
    call oplw
    mov $0x8004,%ax
    call oplw
    test $0xE0,%bl
    jnz 2f
    and $0xE0,%bh
    cmp $0xC0,%bh
    jne 2f
    test $0x06,%bl
    jnz 3f
    movb $1,opl3
3:  clc
    ret
2:  stc
    ret

# every voice off, the rhythm mode off, the levels down, OPL2 mode
silence:
    mov $0x388,%dx
    call silence1
    cmpb $0,opl3
    je 1f
    mov $0x38A,%dx
    call silence1
    mov $0x0004,%ax             # no four operator voices
    call oplw
    mov $0x0005,%ax             # OPL2 mode
    call oplw
1:  ret
silence1:
    mov $0xB0,%al
1:  xor %ah,%ah
    call oplw
    inc %al
    cmp $0xB9,%al
    jne 1b
    mov $0x40,%al
2:  mov $0x3F,%ah
    call oplw
    inc %al
    cmp $0x56,%al
    jne 2b
    mov $0x80,%al               # fast releases
3:  mov $0x0F,%ah
    call oplw
    inc %al
    cmp $0x96,%al
    jne 3b
    mov $0xBD,%al
    xor %ah,%ah
    call oplw
    ret

# the data (in .text: one flat .COM)
usage:    .ascii "FMPLAY plays an .FM file on the FM chip: FMPLAY LANTERN.FM\r\n$"
nomem:    .ascii "Not enough memory\r\n$"
noopen:   .ascii "Can't open the file\r\n$"
notfm:    .ascii "Not an .FM file\r\n$"
noopl:    .ascii "No FM chip (AdLib, Sound Blaster) at 388h\r\n$"
needopl3: .ascii "This music needs an OPL3 (a Sound Blaster Pro 2 or 16)\r\n$"
playing:  .ascii "Playing on $"
chip2:    .ascii "an OPL2: $"
chip3:    .ascii "an OPL3: $"
crlf:     .ascii " (any key stops)\r\n$"
opl3:     .byte 0
    .balign 2
songseg:  .word 0
nevents:  .word 0
rate:     .word 700
divisor:  .word 0
ticks:    .word 0
acc:      .word 0
target:   .word 0
old8:     .word 0,0
fname:    .space 80
