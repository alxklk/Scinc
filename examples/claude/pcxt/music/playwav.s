# playwav.s - PLAYWAV.COM: plays a .WAV file (PCM, 8 or 16 bit, mono or
# stereo) on a Sound Blaster, by DMA in auto-init mode: two halves of a
# buffer, each refilled from the file when its interrupt says it has been
# played. Any key stops it.
#   PLAYWAV RAIN16.WAV
# Where the card is comes from BLASTER (A220 I5 D1 H5; those without it).
# A Sound Blaster 16 (DSP 4.xx) plays the file as it is: 8 bit on DMA D,
# 16 bit on the high DMA H. A Pro (DSP 3.xx) plays 8 bit, mono or stereo
# (by its mixer's stereo switch, at high speed), a 16 bit file turned to
# 8 bit as it is read; a Sound Blaster 2.0 mono 8 bit.
    .code16
    .arch i8086
    .text
    .globl _start

HALF = 8192                     # a half of the DMA buffer, in bytes

_start:
    cld
    mov $0x81,%si               # the file name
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
    jne 4f
    mov $usage,%dx
    jmp fail
4:  call blaster
    mov $0x4A,%ah               # keep 64K for the program
    mov $0x1000,%bx
    int $0x21
    mov $0x48,%ah               # 32K for the DMA buffer: 16K of it in one
    mov $0x800,%bx              # 64K (128K) page
    int $0x21
    jnc 1f
    mov $nomem,%dx
    jmp fail
    # the physical address p = AX*16; if p..p+16K crosses a 64K boundary
    # (then a 128K one too, for 16 bit DMA), that boundary: it is inside
    # the first 16K of the 32K
1:  mov %ax,%dx
    mov $4,%cl
    shl %cl,%ax                 # the low 16 bits
    mov $12,%cl
    shr %cl,%dx                 # bits 16-19
    mov %ax,%cx
    add $2*HALF,%cx
    jnc 2f
    jz 2f                       # ending at the boundary is fine
    xor %ax,%ax
    inc %dx
2:  mov %ax,bufLo
    mov %dl,bufHi
    mov $12,%cl                 # the segment: p>>4
    mov %dx,%bx
    shl %cl,%bx
    mov $4,%cl
    shr %cl,%ax
    or %ax,%bx
    mov %bx,bufSeg

    call dspreset
    jnc 1f
    mov $nosb,%dx
    jmp fail
1:  mov $0xE1,%al               # the version
    call dspw
    call dspr
    mov %al,vmaj
    call dspr
    mov %al,vmin

    # the file: RIFF, WAVE, then chunks to "data"
    mov $0x3D00,%ax
    mov $fname,%dx
    int $0x21
    jnc 1f
    mov $noopen,%dx
    jmp fail
1:  mov %ax,handle
    mov $12,%cx
    mov $hdr,%dx
    call fread
    cmpw $0x4952,hdr            # "RI"
    jne badwav
    cmpw $0x4157,hdr+8          # "WA"
    jne badwav
chunk:
    mov $8,%cx
    mov $hdr,%dx
    call fread
    cmp $8,%ax
    jne badwav
    cmpw $0x6D66,hdr            # "fm"
    jne 2f
    mov $16,%cx
    mov $fmt,%dx
    call fread
    mov hdr+4,%dx
    sub $16,%dx
    xor %cx,%cx
    jmp 3f
2:  cmpw $0x6164,hdr            # "da"
    je 4f
    mov hdr+4,%dx
    mov hdr+6,%cx
3:  mov $0x4201,%ax             # skip the rest of the chunk
    mov handle,%bx
    int $0x21
    jmp chunk
4:  mov hdr+4,%ax
    mov %ax,left
    mov hdr+6,%ax
    mov %ax,left+2
    cmpw $1,fmt                 # PCM
    jne badwav
    mov fmt+2,%al               # channels
    mov %al,chans
    mov fmt+14,%al              # bits
    mov %al,bits
    mov fmt+4,%ax               # the rate (up to 65535)
    mov %ax,wrate
    cmpw $0,fmt+6
    jne badwav

    # how: 1 the 16's 16 bit, 2 the 16's 8 bit, 3 the Pro/2.0's 8 bit
    cmpb $4,vmaj
    jb 1f
    movb $2,how
    cmpb $16,bits
    jne 2f
    movb $1,how
    jmp 2f
1:  movb $3,how
    cmpb $16,bits
    jne 3f
    movb $1,conv                # 16 bit to 8 as it is read
3:  cmpb $2,chans
    jne 2f
    cmpb $3,vmaj
    jae 2f
    mov $nostereo,%dx
    jmp fail
2:  call info

    # the first two halves (a short file: the halves to play)
    movb $0,stopin
    xor %bx,%bx
    call fill
    cmp $0,%ax
    je 1f
    movb $1,stopin
    jmp 2f
1:  mov $1,%bx
    call fill
    mov %al,stopin
2:  call dmastart
    call irqhook
    call dspstart
    movb $0,nexthalf
play:
    mov $1,%ah
    int $0x16
    jz 1f
    xor %ah,%ah
    int $0x16
    jmp stop
1:  cmpb $0,done
    je play
    cli
    decb done
    sti
    cmpb $0,stopin              # the end is coming: count the halves,
    je 2f                       # each played one silent now (the DSP
    mov nexthalf,%bl            # goes on into the next before it stops)
    xor %bh,%bh
    call quiet
    xorb $1,nexthalf
    decb stopin
    jz stop
    jmp play
2:  mov nexthalf,%bl
    xor %bh,%bh
    call fill
    xorb $1,nexthalf
    cmp $0,%ax                  # all the file in this half?
    je play
    mov %al,stopin              # 1: the half playing now is the last,
    jmp play                    # 2: the one just filled

stop:
    cmpb $1,how
    jne 1f
    mov $0xD5,%al               # pause 16 bit, end auto-init
    call dspw
    mov $0xD9,%al
    call dspw
    jmp 3f
1:  mov $0xD0,%al
    call dspw
    cmpb $3,vmaj
    jb 3f
    mov $0xDA,%al
    call dspw
3:  mov $0xD3,%al               # the speaker off
    call dspw
    call dmastop
    call irqunhook
    cmpb $3,how
    jne 4f
    cmpb $2,chans
    jne 4f
    mov $0x0E,%al               # the Pro's mixer: mono again
    mov $0x00,%ah
    call mixw
4:  call dspreset
    mov handle,%bx
    mov $0x3E,%ah
    int $0x21
    mov $0x4C00,%ax
    int $0x21

badwav:
    mov $notwav,%dx
fail:
    mov $9,%ah
    int $0x21
    mov $0x4C01,%ax
    int $0x21

# ---------------------------------------------------------------- the file
# CX bytes to DS:DX; AX: how many it gave
fread:
    mov handle,%bx
    mov $0x3F,%ah
    int $0x21
    jnc 1f
    xor %ax,%ax
1:  ret

# a half (BX 0 or 1) from the file, the rest silence; AX: 0 while the file
# lasts, else 2 (some of it was in this half) or 1 (none was)
fill:
    push %es
    mov bufSeg,%es
    mov %bx,%di
    mov $13,%cl
    shl %cl,%di                 # *HALF
    push %di
    mov $HALF,%cx               # bytes of the file: HALF, twice for conv
    cmpb $0,conv
    je 1f
    shl %cx
1:  cmpw $0,left+2
    jne 2f
    cmp left,%cx
    jbe 2f
    mov left,%cx
2:  sub %cx,left
    sbbw $0,left+2
    mov %cx,want
    cmpb $0,conv
    jne 3f
    # straight into the buffer
    push %ds
    mov handle,%bx
    mov %es,%ax
    mov %di,%dx
    mov %ax,%ds
    mov $0x3F,%ah
    int $0x21
    pop %ds
    jnc 4f
    xor %ax,%ax
4:  pop %di
    mov %ax,got
    add %ax,%di
    mov $HALF,%cx
    sub %ax,%cx
    jmp 5f
3:  # 16 bit to 8: read into tmp, take the high bytes
    mov $tmp,%dx
    call fread
    pop %di
    shr %ax
    mov %ax,got
    mov %ax,%cx
    mov $tmp+1,%si
    jcxz 6f
7:  lodsb
    inc %si
    xor $0x80,%al
    stosb
    loop 7b
6:  mov $HALF,%cx
    sub got,%cx
5:  # the rest: silence
    mov $0x80,%al
    cmpb $1,how
    jne 8f
    xor %al,%al
8:  rep stosb
    pop %es
    xor %ax,%ax
    mov got,%cx
    cmp $HALF,%cx
    je 9f
    mov $1,%ax
    jcxz 9f
    mov $2,%ax
9:  cmpw $0,left            # the file used up exactly at the half's end
    jne 1f
    cmpw $0,left+2
    jne 1f
    cmp $0,%ax
    jne 1f
    mov $2,%ax
1:  ret

# a half (BX) of silence
quiet:
    push %es
    mov bufSeg,%es
    mov %bx,%di
    mov $13,%cl
    shl %cl,%di
    mov $HALF,%cx
    mov $0x80,%al
    cmpb $1,how
    jne 1f
    xor %al,%al
1:  rep stosb
    pop %es
    ret

# ---------------------------------------------------------------- BLASTER
# A, I, D, H from the environment
blaster:
    mov 0x2C,%es                # the environment
    xor %di,%di
1:  cmpb $0,%es:(%di)
    je 9f
    mov $bvar,%si
    push %di
    mov $8,%cx
    repe cmpsb
    je 2f
    pop %di
3:  cmpb $0,%es:(%di)           # the next string
    je 4f
    inc %di
    jmp 3b
4:  inc %di
    jmp 1b
2:  add $2,%sp
    mov %di,%si
5:  mov %es:(%si),%al
    inc %si
    cmp $0,%al
    je 9f
    and $0xDF,%al
    cmp $'A',%al
    jne 6f
    call hexnum
    mov %ax,base
    jmp 5b
6:  cmp $'I',%al
    jne 7f
    call decnum
    mov %al,irq
    jmp 5b
7:  cmp $'D',%al
    jne 8f
    call decnum
    mov %al,dma8
    jmp 5b
8:  cmp $'H',%al
    jne 5b
    call decnum
    mov %al,dma16
    jmp 5b
9:  push %ds
    pop %es
    ret

hexnum:
    xor %dx,%dx
1:  mov %es:(%si),%al
    sub $'0',%al
    cmp $10,%al
    jb 2f
    and $0xDF,%al
    sub $7,%al
    cmp $10,%al
    jb 3f
    cmp $16,%al
    jae 3f
2:  mov $4,%cl
    shl %cl,%dx
    xor %ah,%ah
    add %ax,%dx
    inc %si
    jmp 1b
3:  mov %dx,%ax
    ret

decnum:
    xor %dx,%dx
1:  mov %es:(%si),%al
    sub $'0',%al
    cmp $10,%al
    jae 2f
    mov %dl,%ah
    shl %dl
    shl %dl
    add %ah,%dl
    shl %dl
    add %al,%dl
    inc %si
    jmp 1b
2:  mov %dl,%al
    ret

# ---------------------------------------------------------------- the DSP
dspreset:
    mov base,%dx
    add $6,%dx
    mov $1,%al
    out %al,%dx
    mov $100,%cx
1:  in %dx,%al
    loop 1b
    xor %al,%al
    out %al,%dx
    mov $1000,%cx
2:  call dspr0
    jc 3f
    cmp $0xAA,%al
    je 4f
3:  loop 2b
    stc
    ret
4:  clc
    ret

# a byte if one is there: CF clear
dspr0:
    mov base,%dx
    add $0x0E,%dx
    in %dx,%al
    test $0x80,%al
    jz 1f
    sub $4,%dx
    in %dx,%al
    clc
    ret
1:  stc
    ret

dspr:
    push %cx
    xor %cx,%cx
1:  call dspr0
    jnc 2f
    loop 1b
2:  pop %cx
    ret

dspw:
    push %cx
    push %ax
    mov base,%dx
    add $0x0C,%dx
    xor %cx,%cx
1:  in %dx,%al
    test $0x80,%al
    jz 2f
    loop 1b
2:  pop %ax
    out %al,%dx
    pop %cx
    ret

# the mixer: register AL, value AH
mixw:
    mov base,%dx
    add $4,%dx
    out %al,%dx
    inc %dx
    mov %ah,%al
    out %al,%dx
    ret

mixr:
    mov base,%dx
    add $4,%dx
    out %al,%dx
    inc %dx
    in %dx,%al
    ret

dspstart:
    mov $0xD1,%al               # the speaker on
    call dspw
    cmpb $3,how
    je pro
    # the 16: the rate, then Bxh/Cxh with the mode and the count
    mov $0x41,%al
    call dspw
    mov wrate+1,%al
    call dspw
    mov wrate,%al
    call dspw
    mov $0xC6,%al               # 8 bit, auto-init, FIFO
    mov $0x00,%ah               # unsigned
    mov $HALF-1,%bx
    cmpb $1,how
    jne 1f
    mov $0xB6,%al               # 16 bit
    mov $0x10,%ah               # signed
    mov $HALF/2-1,%bx
1:  cmpb $2,chans
    jne 2f
    or $0x20,%ah
2:  call dspw
    mov %ah,%al
    call dspw
    mov %bl,%al
    call dspw
    mov %bh,%al
    call dspw
    ret
pro:
    # the time constant: 256 - 1000000/(rate*channels)
    mov wrate,%bx
    cmpb $2,chans
    jne 1f
    shl %bx
    mov $0x0E,%al               # the mixer's stereo switch
    call mixr
    mov %al,%ah
    or $0x02,%ah
    mov $0x0E,%al
    call mixw
1:  mov $0x000F,%dx             # 1000000 = 0F:4240, rounded
    mov $0x4240,%ax
    div %bx
    shl %dx
    cmp %bx,%dx
    jb 4f
    inc %ax
4:  neg %al
    push %ax
    mov $0x40,%al
    call dspw
    pop %ax
    call dspw
    mov $0x48,%al               # the block
    call dspw
    mov $((HALF-1)&255),%al
    call dspw
    mov $((HALF-1)>>8),%al
    call dspw
    mov $0x1C,%al               # auto-init
    cmpb $2,chans               # stereo, or fast: high speed
    je 2f
    cmp $23000,%bx
    jb 3f
2:  mov $0x90,%al
3:  call dspw
    ret

# ---------------------------------------------------------------- DMA
dmastart:
    cmpb $1,how
    je 2f
    mov dma8,%bl                # 8 bit: the first controller
    and $3,%bl
    mov %bl,%al
    or $4,%al
    out %al,$0x0A               # masked
    xor %al,%al
    out %al,$0x0C
    mov %bl,%al
    or $0x58,%al                # single, auto-init, read
    out %al,$0x0B
    xor %bh,%bh
    mov %bx,%dx
    shl %dx                     # its address port
    mov bufLo,%ax
    out %al,%dx
    mov %ah,%al
    out %al,%dx
    inc %dx                     # its count
    mov $2*HALF-1,%ax
    out %al,%dx
    mov %ah,%al
    out %al,%dx
    mov pages8(%bx),%dl
    xor %dh,%dh
    mov bufHi,%al
    out %al,%dx
    mov %bl,%al
    out %al,$0x0A               # unmasked
    ret
2:  mov dma16,%bl               # 16 bit: the second, in words
    and $3,%bl
    mov %bl,%al
    or $4,%al
    out %al,$0xD4
    xor %al,%al
    out %al,$0xD8
    mov %bl,%al
    or $0x58,%al
    out %al,$0xD6
    xor %bh,%bh
    mov %bx,%dx
    shl %dx
    shl %dx
    add $0xC0,%dx               # its address port: C0h + 4n
    mov bufLo,%ax               # the word address: (p>>1)&FFFFh
    mov bufHi,%cl
    shr %cl
    rcr %ax
    out %al,%dx
    mov %ah,%al
    out %al,%dx
    add $2,%dx                  # its count, in words
    mov $HALF-1,%ax
    out %al,%dx
    mov %ah,%al
    out %al,%dx
    mov pages16(%bx),%dl
    xor %dh,%dh
    mov bufHi,%al
    and $0xFE,%al
    out %al,%dx
    mov %bl,%al
    out %al,$0xD4
    ret

dmastop:
    cmpb $1,how
    je 1f
    mov dma8,%al
    and $3,%al
    or $4,%al
    out %al,$0x0A
    ret
1:  mov dma16,%al
    and $3,%al
    or $4,%al
    out %al,$0xD4
    ret

# ---------------------------------------------------------------- the IRQ
irqhook:
    mov irq,%al
    add $8,%al
    cmpb $8,irq
    jb 1f
    add $0x60,%al               # 70h-77h
1:  mov %al,vec
    mov $0x35,%ah
    int $0x21
    mov %bx,oldvec
    mov %es,oldvec+2
    push %ds
    pop %es
    mov vec,%al
    mov $0x25,%ah
    mov $isr,%dx
    int $0x21
    mov irq,%cl
    and $7,%cl
    mov $1,%ah
    shl %cl,%ah
    not %ah
    cmpb $8,irq
    jb 2f
    in $0xA1,%al
    and %ah,%al
    out %al,$0xA1
    in $0x21,%al                # and IRQ 2, the cascade
    and $0xFB,%al
    out %al,$0x21
    ret
2:  in $0x21,%al
    and %ah,%al
    out %al,$0x21
    ret

irqunhook:
    mov irq,%cl
    and $7,%cl
    mov $1,%ah
    shl %cl,%ah
    cmpb $8,irq
    jb 1f
    in $0xA1,%al
    or %ah,%al
    out %al,$0xA1
    jmp 2f
1:  in $0x21,%al
    or %ah,%al
    out %al,$0x21
2:  push %ds
    lds oldvec,%dx
    mov %cs:vec,%al
    mov $0x25,%ah
    int $0x21
    pop %ds
    ret

isr:
    push %ax
    push %dx
    incb %cs:done
    mov %cs:base,%dx            # acknowledged: 22Eh (8 bit), 22Fh (16)
    add $0x0E,%dx
    cmpb $1,%cs:how
    jne 1f
    inc %dx
1:  in %dx,%al
    mov $0x20,%al
    cmpb $8,%cs:irq
    jb 2f
    out %al,$0xA0
2:  out %al,$0x20
    pop %dx
    pop %ax
    iret

# ---------------------------------------------------------------- messages
info:
    mov $msg1,%dx
    call puts
    mov vmaj,%al
    call putdec
    mov $'.',%dl
    call putc
    mov vmin,%al
    aam
    add $0x3030,%ax
    push %ax
    mov %ah,%dl
    call putc
    pop %ax
    mov %al,%dl
    call putc
    mov $msg2,%dx
    call puts
    mov wrate,%ax
    call putnum
    mov $msg3,%dx
    call puts
    mov bits,%al
    call putdec
    mov $msg4,%dx
    call puts
    mov $mono,%dx
    cmpb $2,chans
    jne 1f
    mov $stereo,%dx
1:  call puts
    cmpb $0,conv
    je 2f
    mov $as8,%dx
    call puts
2:  mov $msg5,%dx
    call puts
    ret

puts:
    mov $9,%ah
    int $0x21
    ret

putc:
    mov $2,%ah
    int $0x21
    ret

putdec:
    xor %ah,%ah
putnum:
    xor %cx,%cx
    mov $10,%bx
1:  xor %dx,%dx
    div %bx
    push %dx
    inc %cx
    or %ax,%ax
    jnz 1b
2:  pop %dx
    add $'0',%dl
    call putc
    loop 2b
    ret

# the data (in .text: one flat .COM)
usage:    .ascii "PLAYWAV plays a .WAV file on a Sound Blaster: PLAYWAV RAIN16.WAV\r\n$"
nomem:    .ascii "Not enough memory\r\n$"
nosb:     .ascii "No Sound Blaster (see SET BLASTER)\r\n$"
noopen:   .ascii "Can't open the file\r\n$"
notwav:   .ascii "Not a PCM .WAV file\r\n$"
nostereo: .ascii "Stereo needs a Sound Blaster Pro or 16\r\n$"
msg1:     .ascii "Sound Blaster DSP $"
msg2:     .ascii ": $"
msg3:     .ascii " Hz, $"
msg4:     .ascii " bit $"
mono:     .ascii "mono$"
stereo:   .ascii "stereo$"
as8:      .ascii " (played as 8 bit)$"
msg5:     .ascii " (any key stops)\r\n$"
bvar:     .ascii "BLASTER="
pages8:   .byte 0x87,0x83,0x81,0x82
pages16:  .byte 0x8F,0x8B,0x89,0x8A
irq:      .byte 5
dma8:     .byte 1
dma16:    .byte 5
vmaj:     .byte 0
vmin:     .byte 0
chans:    .byte 1
bits:     .byte 8
how:      .byte 0
conv:     .byte 0
done:     .byte 0
nexthalf: .byte 0
stopin:   .byte 0
vec:      .byte 0
bufHi:    .byte 0
    .balign 2
base:     .word 0x220
bufLo:    .word 0
bufSeg:   .word 0
handle:   .word 0
left:     .word 0,0
want:     .word 0
got:      .word 0
wrate:    .word 0
oldvec:   .word 0,0
hdr:      .space 16
fmt:      .space 16
fname:    .space 80
tmp:                            # 2*HALF bytes past the end (a .COM has 64K)
