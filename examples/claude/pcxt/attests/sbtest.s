# sbtest.s - SBTEST.COM: the Sound Blaster at 220h, IRQ 5, DMA 1 (and 5).
# Prints what it finds and plays (each about half a second):
#   1. the DSP's reset (AA) and version
#   2. 8 bit DMA, single cycle: 11111 bytes of a 444 Hz sine at 22222 Hz
#   3. 8 bit DMA, auto-init: blocks of 2222 bytes until 5 interrupts, then
#      DAh: one more block (6 in all)
#   4. (DSP 3: the Pro) stereo by the mixer, high speed single cycle at
#      43478 bytes a second: a 435 Hz sine on the left, silence on the right
#   5. (DSP 4: the SB16) 16 bit stereo on DMA 5, auto-init at 22050 Hz: a
#      441 Hz sine on the left, silence on the right; 5 blocks, D9h, one more
#   6. the OPL: AdLib's timer test (00 then C0), OPL3 (status bits 1-2 zero),
#      a 440 Hz note on channel 0, then OPL3 mode with the note on the left
#      only
# Each line: what, then its numbers in hex. With pcxt's -wav the sound is
# recorded; attests/sbcheck.py checks it.
    .code16
    .arch i8086
    .text
    .globl _start
_start:
    mov $msg_reset,%dx
    call puts
    call dsp_reset
    call puthex
    mov $0xE1,%al
    call dsp_write
    call dsp_read
    mov %al,ver
    call puthex8
    call dsp_read
    call puthex8
    call crlf

    # the IRQ 5 handler
    cli
    xor %ax,%ax
    mov %ax,%es
    mov %es:0x34,%ax
    mov %ax,old_off
    mov %es:0x36,%ax
    mov %ax,old_seg
    movw $irq5,%es:0x34
    mov %cs,%es:0x36
    in $0x21,%al
    and $0xDF,%al
    out %al,$0x21
    sti
    push %cs
    pop %es

    # the DMA buffer: at the next 128K boundary above the program
    mov %cs,%ax
    add $0x2000,%ax
    and $0xE000,%ax
    mov %ax,bufseg
    call fill8

    # 2. 8 bit single cycle
    mov $msg_single,%dx
    call puts
    movw $0,irqs
    mov $11110,%cx
    mov $0x49,%bl
    call dma1
    mov $0xD1,%al
    call dsp_write
    mov $0x40,%al
    call dsp_write
    mov $211,%al
    call dsp_write
    mov $0x14,%al
    call dsp_write
    mov $11110&255,%al
    call dsp_write
    mov $11110>>8,%al
    call dsp_write
    mov $1,%cx
    call wait_irqs
    call report

    # 3. 8 bit auto-init
    mov $msg_auto,%dx
    call puts
    movw $0,irqs
    mov $11110,%cx
    mov $0x59,%bl
    call dma1
    mov $0x48,%al
    call dsp_write
    mov $2221&255,%al
    call dsp_write
    mov $2221>>8,%al
    call dsp_write
    mov $0x1C,%al
    call dsp_write
    mov $5,%cx
    call wait_irqs
    mov $0xDA,%al
    call dsp_write
    mov $6,%cx
    call wait_irqs
    call wait_more
    call report

    # 4. the Pro's stereo (DSP 3): the mixer's stereo bit, 8 bit pairs at
    # twice the rate; a 444 Hz sine on the left, silence on the right
    cmpb $3,ver
    jne nopro
    mov $msg_pro,%dx
    call puts
    call fill8st
    mov $0x224,%dx
    mov $0x0E,%al
    out %al,%dx
    inc %dx
    mov $0x02,%al
    out %al,%dx
    movw $0,irqs
    mov $22221,%cx
    mov $0x49,%bl
    call dma1
    mov $0x40,%al
    call dsp_write
    mov $233,%al                # 43478 bytes a second: 21739 pairs
    call dsp_write
    mov $0x48,%al
    call dsp_write
    mov $22221&255,%al
    call dsp_write
    mov $22221>>8,%al
    call dsp_write
    mov $0x91,%al
    call dsp_write
    mov $1,%cx
    call wait_irqs
    call wait_more
    mov $0x224,%dx
    mov $0x0E,%al
    out %al,%dx
    inc %dx
    xor %al,%al
    out %al,%dx
    call dsp_reset              # (out of high speed mode)
    call report
nopro:

    # 5. the SB16's 16 bit stereo
    cmpb $4,ver
    jb no16
    mov $msg_16,%dx
    call puts
    call fill16
    movw $0,irqs
    call dma5
    mov $0x41,%al
    call dsp_write
    mov $0x56,%al
    call dsp_write
    mov $0x22,%al
    call dsp_write
    mov $0xB6,%al
    call dsp_write
    mov $0x30,%al
    call dsp_write
    mov $4409&255,%al           # 2205 frames: 4410 words
    call dsp_write
    mov $4409>>8,%al
    call dsp_write
    mov $5,%cx
    call wait_irqs
    mov $0xD9,%al
    call dsp_write
    mov $6,%cx
    call wait_irqs
    call wait_more
    call report
no16:

    # 6. the OPL
    mov $msg_opl,%dx
    call puts
    mov $0x04,%ah
    mov $0x60,%al
    call opl
    mov $0x04,%ah
    mov $0x80,%al
    call opl
    mov $0x388,%dx
    in %dx,%al
    mov %al,%bl
    mov $0x02,%ah
    mov $0xFF,%al
    call opl
    mov $0x04,%ah
    mov $0x21,%al
    call opl
    mov $2000,%cx
1:  in %dx,%al
    loop 1b
    in %dx,%al
    mov %al,%bh
    mov $0x04,%ah
    mov $0x60,%al
    call opl
    mov $0x04,%ah
    mov $0x80,%al
    call opl
    mov %bl,%al
    call puthex8
    mov %bh,%al
    call puthex8
    call crlf
    # a 440 Hz note: block 4, F-number 580
    mov $notes,%si
2:  lodsw
    cmp $0xFFFF,%ax
    je 3f
    call opl
    jmp 2b
3:  mov $9,%cx
    call wait_ticks
    mov $0xB0,%ah
    mov $0x12,%al
    call opl
    mov $3,%cx
    call wait_ticks
    # OPL3 mode, channel 0 to the left only
    mov $0x05,%ah
    mov $0x01,%al
    call opl3
    mov $0xC0,%ah
    mov $0x10,%al
    call opl
    mov $0xB0,%ah
    mov $0x32,%al
    call opl
    mov $9,%cx
    call wait_ticks
    mov $0xB0,%ah
    mov $0x12,%al
    call opl
    mov $0x05,%ah
    mov $0x00,%al
    call opl3
    mov $msg_done,%dx
    call puts

    # the old IRQ 5
    cli
    in $0x21,%al
    or $0x20,%al
    out %al,$0x21
    xor %ax,%ax
    mov %ax,%es
    mov old_off,%ax
    mov %ax,%es:0x34
    mov old_seg,%ax
    mov %ax,%es:0x36
    sti
    ret

# --- the interrupt: acknowledge both (8 and 16 bit), count
irq5:
    push %ax
    push %dx
    mov $0x22E,%dx
    in %dx,%al
    inc %dx
    in %dx,%al
    mov $0x20,%al
    out %al,$0x20
    pop %dx
    pop %ax
    incw %cs:irqs
    iret

# --- the DSP
dsp_reset:
    mov $0x226,%dx
    mov $1,%al
    out %al,%dx
    mov $100,%cx
1:  in %dx,%al
    loop 1b
    xor %al,%al
    out %al,%dx
    mov $0x22E,%dx
    mov $1000,%cx
2:  in %dx,%al
    test $0x80,%al
    jnz 3f
    loop 2b
    mov $0xFFFF,%ax
    ret
3:  mov $0x22A,%dx
    in %dx,%al
    xor %ah,%ah
    ret

dsp_write:
    push %ax
    mov $0x22C,%dx
1:  in %dx,%al
    test $0x80,%al
    jnz 1b
    pop %ax
    out %al,%dx
    ret

dsp_read:
    mov $0x22E,%dx
    mov $10000,%cx
1:  in %dx,%al
    test $0x80,%al
    jnz 2f
    loop 1b
2:  mov $0x22A,%dx
    in %dx,%al
    ret

# --- DMA channel 1: mode bl, cx+1 bytes from bufseg:0
dma1:
    mov $5,%al
    out %al,$0x0A
    out %al,$0x0C
    mov %bl,%al
    out %al,$0x0B
    mov bufseg,%ax
    mov %ax,%dx
    shl %ax
    shl %ax
    shl %ax
    shl %ax
    out %al,$0x02
    mov %ah,%al
    out %al,$0x02
    mov %dh,%al
    shr %al
    shr %al
    shr %al
    shr %al
    out %al,$0x83
    mov %cl,%al
    out %al,$0x03
    mov %ch,%al
    out %al,$0x03
    mov $1,%al
    out %al,$0x0A
    ret

# --- DMA channel 5: auto-init, 4410 words from bufseg:0
dma5:
    mov $5,%al
    out %al,$0xD4
    out %al,$0xD8
    mov $0x59,%al
    out %al,$0xD6
    mov bufseg,%ax
    mov %ax,%dx
    shl %ax                  # the word address: (seg*16)/2
    shl %ax
    shl %ax
    out %al,$0xC4
    mov %ah,%al
    out %al,$0xC4
    mov %dh,%al
    shr %al
    shr %al
    shr %al
    shr %al
    and $0xFE,%al
    out %al,$0x8B
    mov $4409&255,%al
    out %al,$0xC6
    mov $4409>>8,%al
    out %al,$0xC6
    mov $1,%al
    out %al,$0xD4
    ret

# --- the buffers: a sine of 50 samples, repeated
fill8:
    push %es
    mov bufseg,%es
    xor %di,%di
    mov $240,%bx
1:  mov $sine,%si
    mov $50,%cx
2:  lodsb
    stosb
    loop 2b
    dec %bx
    jnz 1b
    pop %es
    ret

# 8 bit stereo pairs: left the sine, right 128
fill8st:
    push %es
    mov bufseg,%es
    xor %di,%di
    mov $240,%bx
1:  mov $sine,%si
    mov $50,%cx
2:  lodsb
    mov $128,%ah
    stosw
    loop 2b
    dec %bx
    jnz 1b
    pop %es
    ret

# 16 bit stereo: left the sine (signed, x256), right 0
fill16:
    push %es
    mov bufseg,%es
    xor %di,%di
    mov $90,%bx
1:  mov $sine,%si
    mov $50,%cx
2:  lodsb
    sub $128,%al
    mov %al,%ah
    xor %al,%al
    stosw
    xor %ax,%ax
    stosw
    loop 2b
    dec %bx
    jnz 1b
    pop %es
    ret

# --- waits: for cx interrupts (at most 2 s), for cx clock ticks
wait_irqs:
    push %cx
    mov $37,%cx
    call ticks_from
    pop %cx
1:  cmp %cx,irqs
    jae 2f
    call ticks_left
    jnz 1b
2:  ret

# a little longer (another interrupt would come in 0.2 s)
wait_more:
    mov $4,%cx
    jmp wait_ticks

wait_ticks:
    call ticks_from
1:  call ticks_left
    jnz 1b
    ret

ticks_from:
    push %ds
    xor %ax,%ax
    mov %ax,%ds
    mov 0x46C,%ax
    pop %ds
    add %cx,%ax
    mov %ax,t_end
    ret

# ZF set when the time is up
ticks_left:
    push %ds
    xor %ax,%ax
    mov %ax,%ds
    mov 0x46C,%ax
    pop %ds
    cmp t_end,%ax
    ret

report:
    mov irqs,%ax
    call puthex
    call crlf
    ret

# --- the OPL: register ah, value al (first bank; opl3: the second)
opl:
    push %dx
    push %ax
    mov $0x388,%dx
    xchg %al,%ah
    out %al,%dx
    inc %dx
    xchg %al,%ah
    out %al,%dx
    pop %ax
    pop %dx
    ret
opl3:
    push %dx
    push %ax
    mov $0x38A,%dx
    xchg %al,%ah
    out %al,%dx
    inc %dx
    xchg %al,%ah
    out %al,%dx
    pop %ax
    pop %dx
    ret

# --- printing
puts:
    mov $9,%ah
    int $0x21
    ret
crlf:
    mov $msg_crlf,%dx
    jmp puts
puthex8:
    push %ax
    push %cx
    mov $2,%cx
    mov %al,%ah
    jmp 1f
puthex:
    push %ax
    push %cx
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
    int $0x21
    pop %ax
    loop 1b
    mov $' ',%dl
    mov $2,%ah
    int $0x21
    pop %cx
    pop %ax
    ret

msg_reset:  .ascii "DSP reset, version: $"
msg_single: .ascii "8 bit single cycle, interrupts: $"
msg_auto:   .ascii "8 bit auto-init, interrupts: $"
msg_16:     .ascii "16 bit stereo auto-init, interrupts: $"
msg_pro:    .ascii "Pro stereo high speed, interrupts: $"
msg_opl:    .ascii "OPL status before, after the timer: $"
msg_done:   .ascii "done$"
msg_crlf:   .ascii "\r\n$"

# the note: register, value (ah, al as words: value low)
notes:
    .byte 0x21,0x20, 0x21,0x23     # sustained, multiple 1
    .byte 0x3F,0x40, 0x00,0x43     # the modulator silent, the carrier loud
    .byte 0xF0,0x60, 0xF0,0x63     # attack at once, no decay
    .byte 0x07,0x80, 0x07,0x83
    .byte 0x01,0xC0
    .byte 0x44,0xA0, 0x32,0xB0     # F-number 580, block 4, key on
    .word 0xFFFF

# 50 samples of a sine, 8 bit unsigned (amplitude 100)
sine:
    .byte 128,141,153,165,176,187,196,205,212,218
    .byte 223,226,228,228,226,223,218,212,205,196
    .byte 187,176,165,153,141,128,115,103,91,80
    .byte 69,60,51,44,38,33,30,28,28,30
    .byte 33,38,44,51,60,69,80,91,103,115

ver: .byte 0
irqs: .word 0
old_off: .word 0
old_seg: .word 0
bufseg: .word 0
t_end: .word 0
