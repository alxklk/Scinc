# IBM PC/XT emulator

An IBM PC/XT (model 5160) written in Scinc: an 8088 at 4.77 MHz (or an
80286) with 640K of memory, a VGA (or CGA) card, two floppy drives, the
PC speaker, a serial mouse and a Sound Blaster Pro. It starts GLaBIOS, an
open source XT BIOS, which boots FreeDOS from a floppy.

    Scinc pcxt.cpp [-a disk] [-b disk] [-s scale] [-286 [MHz]] [-cga] [-sb none|pro] [-f] [-q]

Run it from this folder: the BIOS is read from `roms/`, and drive A gets
`disks/freedos.img` unless `-a` names another disk. `-b` puts a disk in
drive B. A disk is a floppy image file, a `.zip` with one, or the URL of
either. `-s 3` makes the window 3x (default 2x), `-286` puts an 80286 in
place of the 8088 (at 6 MHz, or the MHz given), `-cga` puts a CGA card in
the PC instead of the VGA, `-sb` chooses the sound card (or none), `-f`
starts in turbo, and `-q` starts with the sound off.

Build the two helper libraries once (they handle dropping, pasting and
downloading):

    ../drop/build_so.sh; ../net/build_so.sh

`pcxt-nodrop.cpp` is the same emulator without them, for systems where they
aren't built or can't be.

In a page (`pcxt.cpp` from `../../html_server.py`) the BIOS and the
FreeDOS disk are embedded. A, B in the menu open the browser's file picker,
and a disk the PC changes is written to the browser's storage with W (the
page's Files button lists it).

`pcat286.cpp` is the same emulator built as a PC/AT: a 286 with protected
mode, an 80287, extended memory and a hard disk (see "The AT" below).
`pcat386.cpp` is that AT with an 80386 and 16M of memory ("The 386"). All
three also build as native programs, 30 to 60 times faster ("Native
build").

FreeDOS takes about 25 seconds to boot on a 4.77 MHz XT, as it did on the
real one. F11 (turbo) runs the PC as fast as the host can, about 7 times
faster natively (a boot to the prompt in under 4 seconds), about 4 times in
a page.

## The menu (F12)

F12 opens the emulator's menu over the screen and F12 or Esc closes it. All
other keys go to the PC.

| Key | |
|-----|-|
| A, B | put a disk in drive A or B: type a file name or URL, Enter |
| H | the AT and the 386: a hard disk image for drive C (a file name or URL; in a page the file picker); drive A is emptied and the PC reset, so it boots from C |
| 1, 2 | eject the disk in A or B |
| X | swap the disks in A and B |
| N | a new empty disk (360K, 720K, 1.2M or 1.44M), formatted for DOS |
| O | open a saved disk again (the last 9 saved) |
| D | where new, opened, dropped and pasted disks and files go: drive A or B (default B) |
| W | write the changed disks back to their files |
| R | reset (a cold boot; Ctrl+Alt+Del in the PC is a warm one) |
| V | the video card: VGA or CGA (a reset) |
| C | the CPU: 8088 at 4.77 MHz, 80286 at 6, 8 or 10 MHz (a reset between 8088 and 286) |
| T | turbo on or off (also F11) |
| S | sound on or off |
| K | the sound card: none, Sound Blaster Pro, Sound Blaster 16 (the AT's) |
| P | paste: a link to a disk, or text to type into the PC |
| PgUp, PgDn | window scale |

A click on the PC's picture captures the mouse (see "The mouse"); F12 lets
it go.

Changes the PC makes to a disk stay in memory until W writes them. A disk
that came from a file is written back to that file; one downloaded or
dropped as data (or taken out of a zip) is written to `disks/` under its
own name. The emulator's own changes are written at once: a new disk, and
a file copied onto one.

To boot another disk, put it in drive A (or press D to drop into A) and
reset.

## Disks

Floppy images of 160K, 180K, 320K, 360K, 720K, 1.2M and 1.44M are taken,
told apart by their size; `.img`, `.ima`, `.dsk`, `.vfd`, `.flp`, `.360`
and `.720` inside a zip. They are sector images (as `dd` makes them), so
copy-protected disks don't work. The XT's drives have no disk-change line:
DOS notices a new disk on its own (after two seconds without disk
activity), as on the real machine.

Drop a file or a link on the window, or paste a link with P in the menu.
A file that isn't a disk image (by its name, or a floppy's size with a
boot sector) is copied into the root folder of the disk in drive B (D:
A), as an 8.3 name in capitals (`my notes.txt` becomes `MYNOTES.TXT`); a
file of that name there is replaced. An empty drive gets a new empty disk
first (of the size N made last, else 1.44M). The disk must be a DOS one
(FAT12), with room in its root folder and for the file. A zip with a disk
image in it gives the image, any other zip is copied as a file. The AT's
DOS sees the copied file at once (the drive's change line); the XT's after
two seconds without disk activity, as with a new disk.

N makes `disks/newN.img`, the first N not taken, formatted as FORMAT
leaves a disk: a boot sector that says it has no system, two FATs, an empty
root folder. The disks saved (by N, a copy onto a disk, or W) are listed in
`disks/disks.lst`, which O shows.

In a page the files are kept in the page's storage (the browser's
localStorage, the Files button above the screen lists them and downloads
them): a new disk, the disks dropped on the page, the files copied onto
them, and W. O opens them again after the page is reloaded. The
browser keeps about 5 MB for a site, so three 1.44M disks or so (past
that a disk is kept only while the page is open, and the page says so); the
dates of the copied files are 1 Jan 2000, a page having no clock for them.
A page can download only from sites that allow it (CORS); when a download
fails it goes once more through the page's own server (`html_server.py`'s
`/fetch`).

`disks/freedos.img` is a 360K FreeDOS 1.3 boot disk made by `mkdisk.sh`:
the FreeDOS kernel and COMMAND.COM, and in `A:\BIN` ATTRIB, CHOICE,
DELTREE, EDIT, FC, FORMAT, MEM, MORE and SYS. `./mkdisk.sh` makes it again
(it downloads the FreeDOS 1.3 Floppy Edition and two packages, and needs
mtools and mkfs.fat). See `disks/README.md` for the licence.

## Keys

The PC gets the scan codes of the keys as they go down and up, so programs
that watch keys (games, EDIT's Alt menus) work. Letters, digits and the
punctuation keys are where the US layout has them; a key the host doesn't
name (on other layouts) types the character it gives, with Shift if the US
layout needs it. The XT keyboard has F1 to F10; F11 and F12 are the
emulator's. The arrows, Home, End, PgUp, PgDn, Ins and Del are the XT's
keypad keys, and Num Lock switches them to digits. The AT and the 386 have
the AT's 101 key keyboard: those keys, the right Ctrl and Alt and the
keypad's Enter and / come with E0h before their codes, as its grey keys do
(programs that read the keyboard themselves, Crystal Dream 2's setup among
them, take only those as arrows).

## What is emulated

- **8088** (`cpu8088.h`, generated by `gen_8088.py`): all documented
  instructions, with the 8088's undocumented behaviour where programs see
  it (flags of DAA/DAS/AAA/AAS, the IDIV quotient after a REP prefix, POP
  CS, SALC, the aliases of the jumps and groups). It passes the
  SingleStepTests 8088 suite; see below. Instruction times are close to
  the 8088's, not exact (no bus or prefetch queue timing).
- **80286** (the same core, `cpu286`): real mode, as on the 286
  accelerator boards and the IBM XT 286. The 186 and 286 instructions
  (PUSHA, POPA, BOUND, ENTER, LEAVE, PUSH and IMUL with an immediate,
  shifts by an immediate, INS, OUTS, and SMSW, LMSW, SGDT, SIDT, LGDT,
  LIDT, CLTS), and where the 286 differs from the 8088: PUSH SP, shift
  counts taken mod 32, flags 12-15 reading 0, exception 6 for undefined
  opcodes, exception 13 for a word at offset FFFFh or an instruction over
  10 bytes, divide errors that return to the DIV, and the BCD adjustments.
  It passes the 80286 single-step tests but one (an IDIV the real chip
  gets wrong in its own way). No protected mode: the XT's bus has 20
  address lines and no memory above 1M. Its speed comes from scaling the
  8088's cycle counts (a 286 needs about a third of them, at its own
  clock); at 6 MHz it runs about 4 times as fast as the 8088. The
  emulator keeps real time at 10 MHz too, natively and in a page (Chrome,
  i7-1355U: about 80% of the time busy at 10 MHz, 60% at 8, 45% at 6, 25%
  with the 8088). Above 10 MHz GLaBIOS's POST is over before the
  refresh DMA channel reaches its terminal count, and it stops with "POST
  Error 0400 DMA". GLaBIOS says "8088" for any CPU that is not a V20.
- **8259** interrupt controller, **8253** timer (all modes; counter 0 the
  clock, 1 the DRAM refresh, 2 the speaker), **8255** keyboard and
  switches, **8237** DMA (channel 2 for the floppy; channel 0's refresh
  is counted for the BIOS's test).
- **NEC 765** floppy controller: read, write, format, seek, recalibrate,
  read ID, sense status.
- **VGA** (`pcvga.h`): the sequencer, graphics and attribute controllers,
  the CRT controller and the DAC at the register level, and 256K of
  memory as four planes, with chain-4, odd/even, write modes 0-3, read
  modes 0 and 1 and the latches. The picture comes from the registers, not
  the mode number: text (8 or 9 dot characters of any height, blink, the
  cursor, 512 characters), 16 colour planar, the CGA compatible modes and
  256 colours chained (mode 13h) or not ("mode X"), and the window takes the
  picture's size (720x400 text, 640x480, 640x400 for the 200 line modes).
  The status register's retraces run at the VGA's own 31.5 kHz and 70 Hz.
  Not drawn: smooth scrolling and the split screen.
- **VGA BIOS** (`pcvgabios.h`): the card's ROM at C000 holds the fonts and
  the video parameter table, and its INT 10h hands each call to the
  emulator, which does it with the PC's registers and memory: the modes 0-7
  and 0Dh-13h, the cursor, pages, scrolling, characters and pixels,
  teletype, palettes and the DAC, fonts (43 and 50 lines), alternate select,
  write string, the display combination and the state table. Not there:
  save/restore state and VESA.
- **CGA**: 40 and 80 column text (blinking or bright backgrounds, the
  cursor), 320x200 in 4 colours (the three palettes) and 640x200 in 2,
  the status register's retrace bits, the CRTC start address. Not the
  snow, composite colours or the 160x100 tricks.
- **Speaker**: timer 2's square wave and the port 61h bit, made into a
  48 kHz sound by the time of every edge (beeps and the PWM tricks
  sound right).

- **COM1** and its **serial mouse** (`pcserial.h`), and the **Sound
  Blaster** (`pcsb.h`, `pcopl.h`): see "The mouse" and "The Sound Blaster".

Not there on the XT: a hard disk (the AT has one), COM2 and the parallel
port, an 8087, MDA, Hercules and EGA. The
XT never had a VGA (it came four years later, with the PS/2); 8-bit VGA
cards for the XT bus were sold, and this is one of those.

## The AT

    Scinc pcat286.cpp [-a disk] [-b disk] [-hd image] [-286 MHz] [-cga] [-sb none|pro|16] [-f] [-q] [-W] [-nofpu]

`pcat286.cpp` defines `PCAT` and includes `pcxt.cpp`: the same window,
menu, video, floppies and speaker, on an IBM PC/AT-like board.

- **80286 with protected mode** at 6 MHz (menu C: 6, 8 or 10): the same
  generated core with protected mode compiled in. It has segment
  descriptors and their checks, privilege levels and IOPL, call, interrupt,
  trap and task gates, task switches and the 286 TSS. Faults carry error
  codes, a double fault escalates to a triple fault, and the triple fault
  resets the CPU. It also has the LDT and task register instructions,
  LOADALL, and the FPU's #NM. The return to real mode is the AT's: a reset
  through the 8042 or port 92h, with the CMOS shutdown byte (codes 5 and
  0Ah resume at 40:67).
- **Memory**: 640K and 3M of extended memory at 1M, with the A20 gate
  (8042 output port, port 92h).
- **Second 8259** on IRQ 2 (IRQ 8-15, vectors 70h-77h), **8042**
  keyboard controller (command byte, output port, self tests, keyboard
  enable/disable, LEDs, typematic), **CMOS** with the MC146818 clock: the
  time comes from the host's RTC (UTC), and the memory sizes and floppy
  types are filled in with a valid checksum. The model byte is FCh.
- **A BIOS extension** at E000 (GLaBIOS is an XT BIOS and finds it at
  boot; the boot screen says "ROM [E000]"). Its INT 13h, 15h, 16h, 19h and
  1Ah stubs hand the calls to the emulator: the AT's INT 15h (block move to
  and from extended memory, 88h, the switch to protected mode, C0h system
  configuration, wait), the CMOS clock's INT 1Ah, the floppies by each
  disk's own geometry with the change line, and the hard disk. INT 16h
  gets the AT keyboard's functions GLaBIOS lacks: 10h-12h (the enhanced
  keyboard's read, status and shift keys) and 05h (put a key in the
  buffer). Without them a program asking 11h sees a key always waiting.
- **Hard disk** (`-hd image`, a raw image as `dd` makes it): drive C to
  INT 13h, and an AT (IDE) controller at 1F0h-1F7h and 3F6h with IRQ 14 for
  systems with their own driver. It supports read and write sectors (CHS
  and LBA), IDENTIFY, setting the translation (91h), and the commands that
  only answer. The geometry comes from the partition table, else 4 heads
  and 17 sectors (up to 34M) or 16 and 63. With `-hd` and no `-a`, drive A
  is empty and the PC boots from C. H in the menu attaches one while the
  emulator runs (in a page too, by the file picker), as does dropping an
  image bigger than a floppy with a partition table; drive A is emptied
  and the PC reset. W in the menu (or `-W` with `-d`) writes the changed
  disks back; in a page that is the browser's storage, where a disk past
  its 5 MB or so is kept only while the page is open.

- **80287 coprocessor** (`fpu287.h`; `-nofpu` takes it out): the eight
  registers are doubles, the precision the real chip gives with its
  precision control at 53 bits (programs that ask for 64 get 53). It has
  every 8087/287 instruction and the 287's ways:
  - the memory formats: 16, 32 and 64 bit integers, 32, 64 and 80 bit
    reals, and 18 digit BCD;
  - the rounding control (FRNDINT, FIST, FBSTP, the 32 bit stores) and the
    24 bit precision;
  - the exceptions with the 287's masked responses (the indefinite,
    infinities, stack overflow and underflow);
  - FPREM's quotient bits and partial results, FXAM, FXTRACT, FSCALE, and
    the transcendental instructions (FPTAN, FPATAN, F2XM1, FYL2X,
    FYL2XP1);
  - FSTENV, FLDENV, FSAVE and FRSTOR in the real and the protected mode
    layouts, and FSTSW AX.

  An unmasked exception raises IRQ 13. The BIOS extension's INT 75h clears
  the coprocessor's busy latch (port F0h), sends the EOIs and calls INT 2,
  as the AT's BIOS does. The 286's MSW bits EM and TS raise exception 7 for
  ESC and WAIT. GLaBIOS finds it through the XT's switch, and its boot
  screen says "FPU [ 8087 ]"; the CMOS equipment byte says so too. Each
  instruction takes the 287's time (it runs at 2/3 of the CPU's clock),
  added to the CPU's: the two don't overlap.

It runs FreeDOS from a floppy or the hard disk (MEM shows 3,072K of
XMS), and Minix 2.0.4's 16 bit protected mode kernel (the i86
`ROOT.MNX` and `USR.MNX` put together on one 1.44M floppy). Minix runs
multiuser, mounts /usr from the floppy's second partition, and reads the
CMOS clock. Its own AT disk driver read the whole 20M disk without an
error and wrote to it.

Natively the AT at 6 MHz runs at about 1.75 times real time (the XT 286
1.8, the 8088 6.8); real mode costs about the same as before, and the
XT's core is unchanged (it is built without `PMODE`).

Not there: a second hard disk, COM2 and the parallel port, the 287's
80 bit precision and its denormals (the host flushes those to zero), and
its affine/projective infinity control.

## The 386

    Scinc pcat386.cpp [-a disk] [-b disk] [-hd image] [-386 MHz] [-cga] [-sb none|pro|16] [-f] [-q] [-W] [-nofpu]

`pcat386.cpp` defines `CPU386` as well as `PCAT`: the AT above with an
80386 at 16 MHz (menu C: 16, 20, 25 or 33 MHz) and 16M of memory, 15M of
it extended (MEM shows 15,360K of XMS). Its CPU is `cpu386.h`, generated
by `gen_386.py`, a core of its own:

- **Real mode** with the 386's additions: 32 bit registers, operands and
  addresses (the 66h and 67h prefixes, SIB bytes), FS and GS, MOVZX and
  MOVSX, SETcc, BT, BTS, BTR, BTC, BSF, BSR, SHLD, SHRD, IMUL's new forms,
  the near Jcc, LFS, LGS and LSS. 486 instructions raise exception 6.
- **Protected mode**, 16 and 32 bit: segments with the granularity and
  default size bits, the 386's call, interrupt, trap and task gates (and
  the 286's), task switches with the 386 TSS (and the 286's), the I/O
  permission bitmap, CR0, CR2 and CR3, and exceptions with their error
  codes, the double fault and shutdown. INT n, INT3, INTO and INT1 start
  their handler with no single step trap (TF), which comes back with the
  IRET: JEMMEX's ring 0 handlers rely on it when Panic steps through
  itself.
- **Paging**: two levels of 4K pages, the accessed and dirty bits, the
  user/supervisor and read/write checks (the supervisor writes to
  read-only pages, as on the 386), page faults with their error code and
  CR2, and a TLB that a load of CR3 flushes.
- **Virtual 8086 mode**: INT, PUSHF, POPF, CLI, STI and IRET fault to the
  monitor below IOPL 3, the I/O bitmap checks IN and OUT, and interrupts
  go through the IDT to ring 0 with the segment registers saved.
- **The 287** gets the 387's FUCOM, FUCOMP, FUCOMPP, FPREM1, FSIN, FCOS,
  FSINCOS, and FSTENV, FLDENV, FSAVE and FRSTOR's 32 bit layouts.

Each instruction takes about its 386 clock count. GLaBIOS times its POST's
DMA test with a loop that is too short at more than about 10 MHz, so the
POST runs at 8 MHz and the boot (INT 19h) brings the chosen speed. The
AT's BIOS services, written for the 286, keep the top halves of the
registers as they were.

It runs FreeDOS; JEMMEX (FreeDOS's JemmEx: DOS in virtual 8086 mode with
paging, giving EMS, VCPI and upper memory); and CWSDPMI with DJGPP's 32
bit programs: NASM 2.16 assembles a program that then runs, and Lua 5.4
runs scripts, by itself and under JEMMEX through VCPI. The interpreter
runs it at about half of real time (16 MHz); natively it runs at about 30
times real time. It runs in a page as well.

Not there: the debug registers' breakpoints (DR0-DR7 hold what is
written), the TLB test registers, the 386's LOADALL, the 387's 80 bit
precision, and the timing of each memory access.

## The mouse

A Microsoft serial mouse on COM1: an 8250 UART at 3F8h on IRQ 4 (the
divisor, the interrupt registers, the line and modem control and status,
the loopback), with the mouse on its lines. DTR and RTS power the mouse,
and it answers 'M'; its movement and its two buttons go in three byte
packets at the line's rate (1200 baud: about 40 a second). It works on
the XT, the AT and the 386, with any driver for a Microsoft mouse.

A click on the PC's picture captures the mouse: the pointer is hidden and
kept in the window, and its movement and buttons go to the PC's mouse
(the click itself does not). F12 lets it go, as does the window losing
the focus (in a page, Esc too). This is Scinc's `SetMouseCapture`; the
native build does it with SDL's relative mouse mode.

FreeDOS's driver, CuteMouse (CTMOUSE, `base/ctmouse.zip` in the FreeDOS
1.3 repository), finds it by itself:

    CuteMouse v2.1 beta4 [FreeDOS]
    Installed at COM1 (03F8h/IRQ4) in Microsoft mode

That CuteMouse needs a 186 or better (it uses PUSHA as it goes resident):
the AT, or the XT with a 286 (C in the menu). On the 8088 it crashes, as it
would on a real one; an older CuteMouse, or another driver, works there.

## The Sound Blaster

A Sound Blaster at 220h, IRQ 5, DMA 1: on the XT a Sound Blaster Pro 2, on
the AT and the 386 a Sound Blaster 16 (K in the menu, or `-sb`, chooses;
the 16 needs the AT's 16 bit DMA). Programs read where it is from the
BLASTER variable:

    SET BLASTER=A220 I5 D1 T4          (the Pro)
    SET BLASTER=A220 I5 D1 H5 T6       (the 16)

- **The DSP** (`pcsb.h`): version 3.02 (the Pro) or 4.05 (the 16). Reset,
  the version, identification, test register and copyright (the 16)
  commands; direct output (10h); 8 bit DMA output and input, single cycle
  and auto-init, normal and high speed (14h, 1Ch, 90h, 91h, 24h, 2Ch, 98h,
  99h; high speed takes no commands until a reset, or the end of a single
  cycle block), the time constant and the block size; the 16's commands (Bxh and
  Cxh: 8 and 16 bit, signed or not, mono or stereo, with the rates of 41h
  and 42h); silence (80h); pause, continue and the end of auto-init (D0h,
  D4h, D5h, D6h, D9h, DAh); the speaker (D1h, D3h, D8h); the interrupts by
  command (F2h, F3h); and E2h, the DMA identification. The interrupt is acknowledged by reading 22Eh (8 bit) or 22Fh (16
  bit). ADPCM transfers take their time and raise their interrupts but
  make no sound.
- **DMA**: a transfer runs by time, each byte (or word) taken at its
  moment of the sample rate, so a program that reads the DMA controller's
  count sees where the sound is. The 16's 16 bit sound goes on channel 5,
  the AT's second 8237 (C0h-DFh, its page registers 89h-8Fh).
- **The mixer**: the Pro's CT1345 (master, voice, FM, CD, line volumes,
  the stereo switch 0Eh) or the 16's CT1745 (its 5 bit volumes 30h-35h,
  the Pro's registers mapped onto them, the IRQ and DMA settings 80h and
  81h, the interrupt status 82h). The master, voice and FM volumes are
  heard.
- **The FM synthesizer** (`pcopl.h`): a Yamaha OPL3 (an OPL2, the AdLib's,
  until a program sets its NEW bit) at 388h-38Bh, 220h-223h and 228h-229h.
  It has the 36 operators in 18 channels (or four operator ones), all
  eight waveforms, feedback, the envelopes with their key scaling of rate
  and level, tremolo, vibrato, the rhythm mode's five drums, stereo, and
  the two timers that programs find the chip by. The waveforms are made as
  the chip makes them, from a table of the logarithms of a quarter sine and
  a table of powers of 2; the drums take phase bits and a noise
  generator as the chip's do. The envelope times are the data sheet's.
  Each register write takes effect at its own sample.

The sound of each frame, the speaker's, the DSP's (through a filter at
about half its rate) and the FM's, is mixed into 48 kHz stereo. The FM
costs time only while a note sounds. In the interpreter the AT runs a
MIDI song through the FM at about 2.2 times real time, as fast as with no
sound.

FreeDOS's DOSMid (`sound/dosmid.zip`) plays MIDI files on the FM
(`dosmid /noxms /opl song.mid`: the boot disk loads no XMS driver).
Open Cubic Player 2.6 (with DOS/32A in place of its DOS/4GW) plays on the
386's Sound Blaster 16, with its spectrum analyzer.

## The music disk

`disks/music.img` is a 1.44M floppy of music for the Sound Blaster, for
drive B (`-b disks/music.img`, then `B:`). Its pieces are original,
written for it, and so are its two players (8086 code, so they run on the
XT too):

| On the disk | |
|---|---|
| `FMPLAY LANTERN.FM` | "Lantern Road" (58 s) on the FM chip as an OPL2: a vibrato lead, a celesta, three string voices, a bass and the rhythm mode's drums |
| `FMPLAY TWOROOMS.FM` | "Two Rooms" (41 s) on the OPL3: arpeggios going left and right, a wide pad of OPL3 waveforms, a four operator lead |
| `PLAYWAV RAIN8.WAV` | "Rain Machine" (8 s), synthesized: 8 bit mono 22050 Hz, for any Sound Blaster |
| `PLAYWAV RAIN8S.WAV` | the same in 8 bit stereo (a Pro or 16) |
| `PLAYWAV RAIN16.WAV` | the same in 16 bit stereo (a 16; a Pro gets it as 8 bit, but the XT can't read a floppy at its 88K a second) |
| `DOSMID\DOSMID /NOXMS /OPL LANTERN.MID` | the two FM pieces as General MIDI files, played by DOSMid on the FM chip (`TWOROOMS.MID` too) |
| `PLAYALL.BAT` | all of them, one after another (a key skips a piece) |

First `SET BLASTER=A220 I5 D1 T4` (the XT's Pro) or `SET BLASTER=A220 I5
D1 H5 T6` (the AT's 16), as `README.TXT` on the disk says.

FMPLAY plays an `.FM` file: OPL register writes with the time between
them, 700 ticks a second (the PC's timer at 700 Hz, the BIOS's clock still
called 18.2 times a second). It finds the chip as AdLib programs do, by
its timer, and an OPL3 by its status. PLAYWAV plays a WAV file by
auto-init DMA, refilling each half of its buffer from the file when the
card's interrupt says it has been played: a 16 as the file is (16 bit on
DMA 5), a Pro in 8 bit (stereo by its mixer, at high speed). The Pro's
rates come from its time constant: 22222 Hz for 22050 mono, 21739 Hz for
stereo.

`music/` makes it all: `gen_music.py` writes the pieces (the notes, the FM
instruments, the synthesis of the WAVs) and `notes.json` for the checks,
`fmplay.s` and `playwav.s` are the players, and `mkmusic.sh` assembles
them, gets DOSMid 0.9.7 (Mateusz Viste, 2-clause BSD; its licence is in
`DOSMID\DOSMID.TXT` on the disk) from the FreeDOS 1.3 repository, and
writes the disk:

    music/mkmusic.sh                    # python3 with numpy, as, ld, curl, mtools, mkfs.fat

## The demo disk

`mkdemos.sh` makes `disks/demos.img`, a 32M hard disk for the 386 with
FreeDOS and seven classic demos, freeware from the scene.org archive. They
are downloaded when it runs, and the disk is not kept in the repository:

    ./mkdemos.sh                        # curl, unzip, mtools, mkfs.fat, as, ld; the emulator for SYS
    Scinc pcat386.cpp -hd disks/demos.img       # or ../native/build/pcat386

In a page (`pcat386.cpp` from `../../html_server.py`) F12, H picks
`demos.img` with the browser's file picker, or drop it on the page: it
boots from C. Mars runs there too.

| Type | The demo | Its setup |
|---|---|---|
| `MARS` | Mars, Tim Clarke 1993: the voxel landscape; the mouse (CuteMouse) flies | |
| `SECOND` | Second Reality, Future Crew 1993, with its slowdown patch | Sound Blaster Pro; music only with EMS |
| `UNREAL` | Unreal 1.1, Future Crew 1993 | Sound Blaster Pro (Left from the Ultrasound) |
| `PANIC` | Panic, Future Crew 1992 | music only with EMS |
| `CD2` | Crystal Dream 2, Triton 1993 | SoundBlaster, then Enter |
| `HEARTQ` | Heartquake, Iguana 1994 | Select sound device: Stereo SoundBlaster 16 ASP |
| `JUICE` | Juice, Psychic Link 1995 | Enter (it finds the 16) |

FreeDOS's boot menu chooses the memory: 1 (the default) HIMEMX, XMS only;
2 JEMMEX, XMS and EMS (in virtual 8086 mode), which Panic and Second
Reality need for their Sound Blaster music, and under which Juice ("No low
memory!") and Crystal Dream 2 (it refuses V86 mode) don't run. The disk's
`AUTOEXEC.BAT` sets `BLASTER` for the 16 and starts CuteMouse;
`DEMOS.TXT` lists the demos. HIMEMX, JEMMEX and CuteMouse come from the
FreeDOS 1.3 repository (JEMMEX's licence is in `C:\DOS\JEMMLIC.TXT`); each
demo's folder keeps its own text files.

All seven run with their music on the 386 (natively at about 10 times
real time). Heartquake's Plain SoundBlaster stops after its first 4
seconds on the 16 (it plays on `-sb pro`): after DSP 4's DAh and 45h its
interrupt handler starts no further block. That one is not solved.

## Native build

    ../native/build.sh                  # pcxt, pcat286, pcat386 (and ../zxspectrum, ../c64) into ../native/build/
    ../native/build/pcat386 -a disks/freedos.img

g++ compiles the same sources the interpreter runs, unchanged.
`../native/` (shared with the ZX Spectrum and the C64) holds only what
Scinc gives by itself: `scinc_native.h` (force-included: `Time`, `Wait`,
and `float` as `double`, which Scinc's float is), `graphics.h` and
`sound.h` with `sdl_native.cpp` (the window and keys, Scinc's 6x12 font
for the menu, the sound at 48 kHz, files and text dropped on the window,
the clipboard, Scinc's locale; after t2fc-native's SDL layer), and
`http_native.cpp`, which links `../net/http_dl.cpp` in for downloads. It
needs g++ and SDL2's development files (`libsdl2-dev`). Run the programs
from this folder, as the Scinc ones; the options are the same. Scinc's
`char` is signed, as g++'s, and its `int` arithmetic wraps round
(`-fwrapv`). The boot screens, PMTEST, PM386 and FPUTEST give the same
results as in the interpreter.

On FreeDOS's boot (`-d 2400`, the screen drawn each frame):

| | Scinc | native |
|-|-|-|
| `pcxt.cpp` (8088) | 8.7x real time | 250x |
| `pcat286.cpp` (6 MHz) | 2.2x | 100x |
| `pcat386.cpp` (16 MHz) | 0.5x | 31x |

`SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy` runs the `-d` tests with no
display or sound card.

## Files

| File | |
|------|-|
| `pcxt.cpp` | the window, keys, menu, disks and the frame loop |
| `pcmachine.h` | memory, the PIC, the timer, the PPI and keyboard, DMA, the port map |
| `pcfdc.h` | the floppy controller and the drives |
| `pcfat.h` | new empty disks (FAT12), files copied onto a disk, the list of saved disks |
| `pcvideo.h` | the CGA |
| `pcvga.h` | the VGA |
| `pcvgabios.h` | the VGA's BIOS |
| `pcvgadata.h` | its fonts, parameter table and palettes, generated by `genvga.py` from the LGPL VGABIOS |
| `pcsound.h` | the speaker, and the frame's sound to the host |
| `pcserial.h` | COM1 (an 8250) and the serial mouse |
| `pcsb.h` | the Sound Blaster: the DSP, its DMA, the mixer, the ports |
| `pcopl.h` | the Sound Blaster's FM synthesizer, an OPL3 |
| `pcat286.cpp` | the AT: `PCAT` and `pcxt.cpp` |
| `pcat386.cpp` | the AT with a 386: `CPU386`, `PCAT` and `pcxt.cpp` |
| `cpu386.h` | the 386, generated by `gen_386.py` |
| `pcat.h` | the AT's 8042, A20, CMOS clock, ports, and the BIOS extension at E000 with INT 15h, 16h and 1Ah |
| `pchd.h` | the AT's INT 13h (floppies and drive C) and the hard disk controller |
| `fpu287.h` | the AT's 80287 |
| `cpu8088.h` | the CPU, generated by `gen_8088.py` |
| `pcfont.h` | the 8x8 code page 437 font, generated by `genfont.py` from font8x8 (public domain) |
| `cputest.cpp`, `sst_convert.py`, `sst286_convert.py` | the CPU tests |
| `cputest386.cpp`, `sst386_convert.py` | the 386's CPU tests |
| `attests/` | the test programs (`pmtest.s`, `hdtest.s`, `pm386.s`, `mbr.s`, `fpuchk.s`, `gen_fputest.py`, `fpucmp.py`, `sbtest.s`, `sbcheck.py`, `mstest.s`) and `build.sh` |
| `mkdisk.sh` | makes `disks/freedos.img` |
| `mkdemos.sh` | makes `disks/demos.img` (the demos, downloaded) |
| `music/` | makes `disks/music.img`: `gen_music.py`, `fmplay.s`, `playwav.s`, `mkmusic.sh`, and `musiccheck.py` for the tests |
| `roms/glabios.rom` | GLaBIOS 0.4.2 (GPLv3), see `roms/README.md` |

`pcvgadata.h` holds data of the LGPL VGABIOS 0.7a (Plex86/Bochs VGABios,
GNU Lesser General Public License 2.1,
https://savannah.nongnu.org/projects/vgabios): the 8x8, 8x14 and 8x16
fonts, the video parameter table and the DAC palettes. `genvga.py`
makes it again from that release's source:

    python3 genvga.py vgabios-0.7a > pcvgadata.h

## Testing

The CPU against the 8088 single-step tests
(https://github.com/SingleStepTests/8088, recorded from a real 8088):

    python3 sst_convert.py 300 > cputests.txt     # downloads ~330 files once, into sst/
    Scinc cputest.cpp cputests.txt                 # -v lists every failure

300 tests of every opcode (and of every reg field of the group opcodes),
94,500 in all: every one passes.

The 286 against the 80286 real mode tests
(https://github.com/SingleStepTests/80286, from a Harris 80C286, in the
binary MOO format):

    python3 sst286_convert.py 1000 > cputests286.txt   # downloads 325 files once, into sst286/
    Scinc cputest.cpp -286 cputests286.txt

1000 tests of every instruction form, 325,000 in all: all pass but one,
an IDIV of -32319 by 124 that the chip answers with 80h, remainder C1h
instead of a divide error.

The 386 against the 80386 real mode tests
(https://github.com/SingleStepTests/80386, from a 386EX, MOO format):

    python3 sst386_convert.py 100 > cputests386.txt   # downloads 941 files (580 MB) once, into sst386/
    Scinc cputest386.cpp cputests386.txt              # -v lists every failure

100 tests of every instruction form, 94,100 in all: all pass but one, an
AAM by 0, whose flags the 386EX leaves as the division made them. With
500 of each (459,700) 19 fail, all of them the 386EX's or its test
board's: the board's port values, self-modifying REP MOVS and STOS that
the prefetch queue hides, a few IDIV overflow results, and a PUSHAD cut
short by #SS.

`-d N` runs N frames (1/60 s each) without a window as fast as it can, then
prints the text screen and the CPU's registers. `-k text` types the text
from frame 1900 on, when the prompt is up (`-K N` from frame N), `|` for Enter, `{hh}` the scan
code hh (`{38}{21}{a1}{b8}` is Alt+F) and `{--}` a pause of a second.
`-S N` saves the window's picture as `pcxt_shot.png` at frame N and quits.
`-F file` drops the file at frame `-K` (as onto the window; up to 4), or
at frame N after `-J N`:

    Scinc pcxt.cpp -d 3400 -F notes.txt -k 'type b:notes.txt|'

copies `notes.txt` onto a new disk in B: (`disks/new1.img`) and types it.

    Scinc pcxt.cpp -d 2400 -k 'dir /w|mem|'

boots FreeDOS and shows the directory and the memory, and the speed:

    2400 frames in 5.3 s: 7.5x real time

`{Mdx,dy,b}` moves the mouse by dx, dy (down is +) with the buttons b
held (1 left, 2 right), and `-wav file` writes the sound to a file (raw
16 bit stereo at 48 kHz, every frame's, also with `-d`).

`-d` prints the VGA's text screen (or says it shows graphics). Scinc keeps
only about 512 bytes of command line arguments in all and drops the ones
past that, so a long key script goes in a file: `-k @keys.txt` (a line
break is Enter).

The AT's protected mode and hard disk have tests of their own, DOS
programs written in GNU assembler:

    attests/build.sh            # attests/out: PMTEST.COM, HDTEST.COM, PM386.COM, SBTEST.COM, MSTEST.COM, pm.img, hd.img
    Scinc pcat286.cpp -b attests/out/pm.img -d 2600 -k 'b:|pmtest|'

PMTEST makes 88 checks (it prints them in hex, "checks 0058"). In real mode
it checks INT 15h 88h and C0h, the A20 wrap and the 8042's gate, and a
block move to extended memory and back. In protected mode it checks
segment limits, read-only and expand-down segments, null and not-present
selectors, trap and interrupt gates, call gates (with parameters, from
ring 3), LAR, LSL, VERR, VERW and ARPL, the LDT and task register, task
switches by JMP, CALL and INT (NT and the back link), #NM, the 287's
protected mode FSTENV, ring 3's #GP
and #SS, POPF's masking, a double fault and conforming segments. It also
returns to real mode by the 8042's reset and by a triple fault. It prints
only the failures, then the count:

    PMTEST checks 0058, failed 0000

PM386 checks the 386 (pcat386.cpp; 66 checks, "checks 0042"): a 32 bit
stack and SIB addressing, flat 4G segments and the granularity bit, #GP's
error codes, LAR and LSL, a 32 bit trap gate, the debug registers, #UD; a
386 task switch by JMP and by CALL and IRETD (NT, the back link, the busy
bit); ring 3 by IRETD, the I/O bitmap, a 386 call gate with parameters;
paging (translation, the accessed and dirty bits, #PF's error codes and
CR2, a supervisor write to a read-only page, the TLB's flush); virtual 8086
mode (INT, PUSHF and CLI fault, the I/O bitmap, the way out by the #GP
handler); and the return to real mode. PMTEST passes on the 386 too:

    Scinc pcat386.cpp -b attests/out/pm.img -d 2600 -k 'b:|pm386|pmtest|'

    PM386 checks 0042, failed 0000
    PMTEST checks 0058, failed 0000

HDTEST runs from the hard disk, after SYS C: puts FreeDOS on it:

    Scinc pcat286.cpp -a disks/freedos.img -hd attests/out/hd.img -W -d 2600 -k 'sys c:|'
    Scinc pcat286.cpp -hd attests/out/hd.img -d 2600 -K 1500 -k '||pmtest|hdtest|'

(the two Enters answer the date and time). It checks IDENTIFY, reading and
writing by the ports against INT 13h, an absent drive 1, and IRQ 14.

The 287 is checked against the host's own x87 (an x86-64 machine).
`gen_fputest.py` writes 569 tests, x87 instruction sequences with random
operands (seeded), twice: as a Linux program the host runs, and as a DOS
program for the emulator. Each test is fninit, fldcw, two loads, the
instructions and the stores. The 53 bit precision control makes the
host's 80 bit registers hold what the emulator's doubles do, so the
results must be the same bit for bit: both registers on top, the bytes
stored, and the status word's condition codes, TOP and exception flags.
The transcendental instructions may differ by 4 units in the last place.
`build.sh` runs the host's side first and puts its results inside
FPUTEST.COM, which compares and prints the count:

    Scinc pcat286.cpp -b attests/out/pm.img -d 2600 -k 'b:|fputest|fpuchk|'

    FPUTEST 569 tests, 0000 failed (hex)
    FPUCHK ok

SBTEST checks the Sound Blaster by its ports, as a game's driver does,
and plays: the DSP's reset and version; 8 bit DMA output single cycle and
auto-init (6 blocks, the last after DAh) at 22222 Hz; the Pro's stereo by
its mixer at high speed, or the 16's 16 bit stereo on DMA 5 (6 blocks,
D9h); the OPL's timers as AdLib's detection reads them, a 440 Hz note, and
the note on the left only in OPL3 mode. `-wav` records it, and
`sbcheck.py` finds each part's tone, side and length:

    Scinc pcxt.cpp -b attests/out/pm.img -d 2600 -wav xt.raw -k 'b:|sbtest|'
    python3 attests/sbcheck.py xt.raw pro
    Scinc pcat286.cpp -b attests/out/pm.img -d 2300 -K 1100 -wav at.raw -k 'b:|sbtest|'
    python3 attests/sbcheck.py at.raw 16

    DSP reset, version: 00AA 04 05
    8 bit single cycle, interrupts: 0001
    8 bit auto-init, interrupts: 0006
    16 bit stereo auto-init, interrupts: 0006
    OPL status before, after the timer: 00 C0
    ...
      18.76 s   1.14 s  left  444 Hz  right  444 Hz
      20.08 s   0.62 s  left  444 Hz  right    0 Hz
      20.90 s   0.54 s  left  440 Hz  right  440 Hz
      21.54 s   0.48 s  left  440 Hz  right    0 Hz
    all 4 parts as expected

It passes on all three, in the interpreter and natively. MSTEST prints the
mouse driver's position and buttons as they change (see `mstest.s`).

The music disk's pieces are checked the same way: each recorded alone
with `-wav`, then `music/musiccheck.py` compares it with what
`gen_music.py` made (`music/out`): the lengths; Lantern Road's first eight
notes, which the lead plays alone; Two Rooms' left and right apart, each
side's first notes on it; and each WAV against the recording, at the
rate the card played it (a correlation of 0.99 for all three, on the Pro
and the 16):

    Scinc pcxt.cpp -b disks/music.img -d 5500 -wav xt.raw -k 'b:|fmplay lantern.fm|'
    python3 music/musiccheck.py xt.raw lantern
    Scinc pcat286.cpp -b disks/music.img -d 2000 -K 1100 -wav at.raw -k 'b:|set blaster=A220 I5 D1 H5 T6|playwav rain16.wav|'
    python3 music/musiccheck.py at.raw rain16

(the other names: `tworooms`, `rain8`, `rain8s`, `midi-lantern`,
`midi-tworooms`; `dosmid\dosmid /noxms /opl lantern.mid` plays the MIDI
files). All pass on the XT, the AT and the 386.

FPUTEST also writes FPU.OUT, the raw results, and `fpucmp.py` lists each
difference. FPUCHK checks what the comparison can't: FNINIT's state, an
unmasked exception reaching INT 2 through IRQ 13 with the destination left
alone, FSTENV's real mode layout and its masking, FSAVE and FRSTOR, and
FFREE's tags. Both pass in a page as well.
