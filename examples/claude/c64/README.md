# Commodore 64 emulator

A Commodore 64 (PAL) emulator written in Scinc: the 6510 CPU, the VIC-II
video chip with sprites and raster interrupts, the SID sound chip, the two
CIAs, the keyboard and joysticks, the datasette, a 1541 disk drive,
cartridges, and programs and disks loaded through the KERNAL.

    Scinc c64.cpp [-s scale] [-m backend] [-r] [-n] [-l] [-d] [-D] [file or URL]

Build the two helper libraries once (they handle dropping, pasting and
downloading, as in the ZX Spectrum emulator):

    ../drop/build_so.sh; ../net/build_so.sh

`c64-nodrop.cpp` is the same emulator without them, for systems where they
aren't built or can't be (Windows, Mac).

Run it from this folder (the ROMs are read from `roms/`). `-s 3` makes the
window 3x (default 2x), `-m` picks how it is drawn (0 X11, 1 X11 shared
memory, 2 OpenGL, 3 OpenGL with PBO), `-r` uses the free Open ROMs even
when the originals are there (see ROMs below), `-n` inserts the file
without starting it, `-l` loads tapes in real time (see Tapes), and `-d`
and `-D` change how the disk drive is used (see Disk drive).

## ROMs

With the original Commodore ROMs in `roms/` (`basic.rom`, `kernal.rom`,
`chargen.rom`) the emulator is a real C64. They aren't free, so they aren't
included; `roms/README.md` says where to get them.

Without them it uses the MEGA65 Open ROMs, which are free (LGPL-3) and
included. Machine code games mostly work with them, but their BASIC is
unfinished and most BASIC programs fail. The help screen (F9) says which
ROMs are in use.

The 1541 drive needs its own ROM, `roms/1541.rom`, which isn't free
either; without it there is no drive (see Disk drive).

## Native build

    ../native/build.sh ../c64/c64.cpp      # or with no arguments: all the emulators
    ../native/build/c64

g++ compiles the same sources as a native Linux program (SDL2), with what
Scinc provides by itself from `../native/` (see `../pcxt/README.md`,
Native build). Run it from this folder; the options are the same.

## Files

- **`.prg`** (a program), **`.t64`** (a tape archive) and **`.d64`** (a
  1541 disk) are inserted, and the first program starts by itself once the
  machine has booted: it's put in memory and `RUN` (or `SYS address`) is
  typed for you.
- **`LOAD"NAME",8`** loads further files from the inserted disk or archive
  at once, `LOAD"$",8` lists it, and `*` and `?` work in names. A name
  that isn't there is looked for as `name.prg` in the current folder.
- **`SAVE"NAME",8`** writes `name.prg` to the current folder.
- **`.tap`** tapes: see Tapes below.
- **`.crt`** cartridges: normal 8K and 16K, Ultimax, and the Ocean, C64
  Game System / System 3 and Magic Desk bank switching. Shift+F11 removes a
  cartridge. Normal 8K and Ocean banking were tried with small test
  cartridges, not with real games; the other kinds are untested.
- A **`.zip`** opens the first of these inside it. If it holds several
  disks, Shift+F10 inserts the next one (see Disk drive).

## Disk drive

With `roms/1541.rom` there, a 1541 is on the serial bus as device 8, run
as the real one is: its own 6502 running its DOS ROM, its two VIA chips,
and the disk turning under the head, a GCR byte every 26 to 32 cycles.
The `.d64` is turned into those tracks when it's inserted. So programs that
talk to the drive themselves work: fast loaders, demos and games that put
their own code into the drive, the command channel (`OPEN 15,8,15`).

- **LOAD through the KERNAL still reads the `.d64` at once,** as without
  the drive: a program's first file, and LOADs of programs without their
  own loader, take no time. `-D` sends those through the drive too, at
  the speed of the real thing (about 400 bytes a second); `SAVE` then
  writes to the disk.
- **The drive sleeps** while it waits in its ROM's idle loop with the motor
  off and nothing on the bus, so it costs nothing when it isn't used. While
  it works it adds about 2 ms a frame natively (a LOAD through the drive
  at the BASIC prompt: 2.9 ms a frame, against 1.0 ms idle).
- **Shift+F10 changes the disk** while the program runs on, for games and
  demos that ask for the next disk or the other side: the zip's next disk
  if the last file opened was a zip with several, else it asks for a file
  (in a page, the file picker) and inserts that disk without a reset. The
  drive sees the change as on the real machine: half a second without a
  disk.
- What the drive writes stays in memory: it reaches the inserted disk, and
  LOAD reads it, but the `.d64` file isn't changed.
- `-d` takes the drive off the bus (LOADs through the KERNAL still work).
- The help screen (F9) says whether the drive is there.

## Tapes

A `.tap` file is a recording of the tape's signal, pulse by pulse, which is
how most games sold on tape are kept: they load with their own turbo
loaders, which time the pulses themselves. The emulator plays the tape into
the datasette's input (CIA 1's FLAG line) while the program runs the motor,
as the real one does, so these loaders work, loading pictures, music and
border stripes included.

- Opening a tape types `LOAD` and `RUN` as Shift+RUN/STOP does. PLAY counts
  as held while a tape is in.
- Files written in the KERNAL's own tape format are read at once when a
  program asks the KERNAL to LOAD from tape, and the tape moves on past
  them. That's usually the first file, the turbo loader itself. `-l` turns
  this off: the KERNAL then reads them from the tape as on the real
  machine.
- While the tape moves, and for a second after the motor stops, the
  emulator runs as fast as it can, without sound, and draws only 1 frame
  in 8; the bottom line shows how far the tape is. A loader that waits for
  the tape in a loop reading the CIA's flags (`BIT $DC0D`, or `LDA $DC0D`
  and `AND`, then `BEQ` back) has the turns that would all read nothing
  skipped at once. Loading takes 7 to 22 s natively: Boulder Dash 7 s,
  Ghostbusters 10 s (plus its credits screen, shown at normal speed),
  Commando 17 s, Bubble Bobble 22 s.
- F11 (reset) rewinds the tape; opening another file takes it out.
- Writing to tape isn't emulated: `SAVE` to device 1 writes `name.prg` in
  the current folder, as for the disk.

Dropping a file or a link on the window, pasting a link, path or text with
Ctrl+V (or Shift+Insert), and URLs on the command line or in the F10 prompt
all work as in the ZX Spectrum emulator: see `../zxspectrum/README.md`.
Pasted text that isn't a file is typed in, a BASIC listing for example.

## Keys

| PC | C64 |
|----|-----|
| letters, digits, punctuation, Enter, Space | the same keys |
| Shift, Ctrl | SHIFT, CTRL |
| Tab | C= (the Commodore key) |
| Esc | RUN/STOP |
| Backspace | DEL |
| Insert | INST (Shift+DEL) |
| Home | CLR/HOME |
| Delete | RESTORE |
| F1-F8 | the C64's function keys (F2 is Shift+F1, and so on) |
| arrow keys, Alt | joystick, Alt is fire |
| End | the joystick's port: 2, 1, or the C64's cursor keys |

| Key | Does |
|-----|------|
| F9 | help (Shift+F9: next drawing backend) |
| F10 | open a file (in the page: the browser's file picker) |
| Shift+F10 | change the disk, without a reset |
| F11 | reset (Shift+F11: also remove the cartridge) |
| F12 | turbo (Shift+F12: sound on/off) |
| PgUp / PgDn | window scale |
| Ctrl+V, Shift+Insert | paste |

Most games want the joystick in port 2, the default.

## In a browser

`c64.cpp` opened through `../../html_server.py` runs as a page, with
dropping, pasting, URLs and the file picker built in. Options go in the
address: `c64.cpp?-b&https://.../game.d64`. It runs at 50 frames/s, using
about a tenth of the time it has (Bubble Bobble's game: 1.7 ms a frame);
turbo reaches about 11x real time.

## What is emulated

- **6510:** all 256 opcodes, undocumented ones included, with every bus
  cycle in order. `cpu6502.h` is generated by `gen_6502.py` and passes the
  SingleStepTests 6502 suite: 51,200 tests, registers, memory and every bus
  cycle (see Tests). Interrupts follow the chip's timing, including the
  branch and BRK quirks.
- **Memory:** the PLA's banking through the CPU port at `$01` and the
  cartridge lines, colour RAM, the I/O area.
- **VIC-II:** all text and bitmap modes, multicolour and extended colour,
  smooth scrolling, the 38-column and 24-row borders, 8 sprites with
  expansion, multicolour, priority and both kinds of collision. Bad lines
  and sprite DMA take their cycles from the CPU; raster interrupts come at
  the right cycle, and `$D011` writes can start bad lines in mid-line.
  The screen is drawn a line at a time; only border and background colour
  changes are placed within the line, at the cycle they happen.
- **SID:** three voices with all waveforms (band-limited saw and pulse),
  ring modulation and hard sync, the ADSR envelopes with the chip's rate
  table, and the resonant filter with a 6581-like cutoff curve. `$D418`
  sample playback works; voice 3's oscillator and envelope can be read.
- **CIAs:** both timers in all modes (one-shot, B counting A's
  underflows), their interrupts a cycle after the flag as on the old 6526,
  the timer outputs on port B, time of day clocks with alarms, the
  keyboard matrix and joysticks.

Speed in turbo, natively on a fast core (`-b` prints it): Bubble Bobble's
game runs at 10.7x real time (1.8 ms a frame), its raster bar intro at
8x, the BASIC prompt at 15x. Lines whose contents didn't change since the
last frame aren't redrawn; on lines with sprites only the columns under
them are, and colour changes outside the picture's width count from the
line's start or end.

## Limits

- **The 1541 works a byte at a time:** the disk is a stream of whole GCR
  bytes, so copy protections that depend on the exact bits (syncs that
  don't start on a byte, odd densities, half tracks, which read as empty)
  fail. One drive only (device 8), no `.g64` disks, and what it writes
  isn't saved to the `.d64` file.
- **No snapshots,** no saving to tape, and no REU.
- **Tapes:** the motor starts and stops at once (the real one takes a
  moment), and the ROM tape loader with Open ROMs is untested. Version 2
  `.tap` files (C16 and Plus/4 tapes) aren't for the C64.
- **VIC-II effects inside a line** other than colour changes aren't drawn:
  sprites moved or mode bits changed in mid-line, and opened side borders.
  The vertical border is modelled as on the chip, so programs that open
  the top and bottom borders should work; I haven't tried one.
- **CIA timing at single-cycle level** (also what ends Edge of Disgrace's
  side B): most of the Lorenz suite's CIA
  tests fail (`CIA1TB123`, `CIA2TB123`, `CIA1PB6`, `ICR01`, `IMR`,
  `ONESHOT`, `CIA1TA` to `CIA2TB`). They check on which cycle a write to a
  control register, a forced load or a read of the interrupt flags takes
  effect, which the chip delays by one or two cycles through its internal
  pipeline. Games rarely depend on this; some demos and copy protections
  do.
- **PAL only;** no NTSC model.

## Tests

`cputest.cpp` runs the SingleStepTests 6502 suite
(<https://github.com/SingleStepTests/65x02>, folder `6502/v1`, MIT):

    python3 sst_tests.py <65x02>/6502/v1 200 > cputests.txt
    Scinc cputest.cpp cputests.txt

prints `51200 tests, 0 failed`.

The Lorenz test suite (VICE's `testprogs/general/Lorenz-2.15`, four
disks) runs in the emulator: disks 1, 2 and 4 pass completely (every
instruction, CPU port, CPU timing, MMU). On disk 3, `IRQ`, `NMI`,
`CIA1TAB`, `LOADTH` and `CNTO2` pass; the CIA tests that fail are listed
above. `-n` helps to run one of them: `Scinc c64.cpp -n Disk3.d64`, then
`LOAD"ICR01",8` and `RUN`.

Programs checked by running them: Bubble Bobble (`.t64`, raster interrupt
intro, then the game's demo; and its `.tap`, with Firebird's turbo
loader), Boulder Dash, Commando and Ghostbusters from `.tap`, Boulder Dash (`.d64` menu loading the game),
the Giana Sisters collection (two `.d64`s in a zip), Paradroid (`.d64` in a
zip), and BASIC programs that play the SID's waveforms.

Through the 1541: BASIC's `LOAD"$",8` and `SAVE` with `-D`, and Edge of
Disgrace (Booze Design, CSDb release 91085: three `.d64`s in a zip), whose
fast loader runs in the drive. Disk 0 asks for disk 1, Shift+F10 changes
to it, and side A plays through to "FLIP DISK"; after the next Shift+F10,
side B plays several parts and then crashes in one of them, about 7,500
frames after the flip. That crash isn't in the loading: the part's
interrupt reads CIA 1's timer to cancel raster jitter, and one of those
reads gives a value the code doesn't expect (see CIA timing below).

Options for testing: `-q` no sound, `-f` turbo, `-b` print the speed every
250 frames, `-t TEXT` type TEXT (at frame 150, or at `-T N`), `-S N -o
FILE.png` write a screenshot at frame N and quit, `-w FILE` write the sound
as raw 64-bit floats (stereo, 48 kHz), `-v` with `-S`: print the chips'
state and write `c64mem.bin` (and `c64disk.d64`, the inserted disk with
what the drive wrote), `-x N,M` change to the next disk at frames N, M.

## Files

| File | What |
|------|------|
| `c64.cpp` | main program: window, keys, files, the frame loop |
| `c64mach.h` | memory, PLA, CPU port, CIAs, cartridges, ROMs |
| `c64vic.h` | VIC-II |
| `c64sid.h` | SID |
| `c64files.h` | `.prg`, `.t64`, `.d64`, `.tap`, `.crt`; the KERNAL LOAD/SAVE traps |
| `c1541.h` | the 1541 drive: its VIAs, the serial bus, the disk as GCR |
| `gen_6502.py` | generates `cpu6502.h`, and `cpu1541.h` (the drive's CPU) with `--drive` |
| `cputest.cpp`, `sst_tests.py` | the CPU test |
| `c64-nodrop.cpp` | the emulator without the helper libraries |

The `.zip` reader is the ZX Spectrum emulator's (`../zxspectrum/zxzip.h`).
