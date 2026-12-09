# ZX Spectrum 48K / 128K / Pentagon emulator

A ZX Spectrum emulator written in Scinc: Z80 CPU, ULA screen and border,
keyboard, beeper, the 128K's memory paging and AY-3-8912 sound chip, tapes,
snapshots, and TR-DOS disks through a Beta 128 disk interface.

    Scinc zx.cpp [-48|-128|-pentagon] [-s scale] [-m backend] [-nofast] [file or URL]

Build the two helper libraries once (they handle dropping, pasting and
downloading; see below):

    ../drop/build_so.sh; ../net/build_so.sh

`zx-nodrop.cpp` is the same emulator without them, for systems where they
aren't built or can't be (Windows, Mac).

Run it from this folder (the ROMs are read from `roms/`). The default model
is the 128K; `-48` starts a 48K and `-pentagon` (or `-p`) a Pentagon 128. `-s 3` makes the window 3x (default 2x),
and `-m` picks how it is drawn (see Window below).

**Files:** `.tap` and `.tzx` tapes are inserted and loaded at once
(`LOAD ""` is typed for you, or Enter is pressed on the 128K's Tape Loader
menu). `.sna` and `.z80` snapshots (48K and 128K) and `.scr` screens are
loaded directly. `.trd` and `.scl` disks go into drive A and start (see
Disks below). The first of these in a `.zip` is opened the same way. A file whose
name doesn't say what it is is recognised by its contents.
`tapes/demo48.tap` is a small demo made from `tapes/demo48.bas`.

## Dropping, pasting and downloading

Natively (Linux, X11) and in the page (`zx.cpp` from `../../html_server.py`):

- Drop a file on the window: a tape, snapshot, screen or `.zip`.
- Drop a link, or paste one with Ctrl+V (or Shift+Insert): the file is
  downloaded and opened, zips included.
- Paste any other text and it is typed in, a BASIC listing for example.
  This works in 128 BASIC; the 48K editor wants keyword keys.
- A URL works in the F4 prompt and on the command line too:
  `Scinc zx.cpp https://.../Game.tzx.zip`.
- In the page, F4 opens the browser's file picker. A dropped file arrives as
  its bytes; a page can't open paths.

Without the libraries built, `zx.cpp` stops at compile time with "Could not
load dynamic lib"; run `zx-nodrop.cpp` then. See `../drop/README.md` for
how dropping works natively.

A page can download only from sites that allow it (CORS). When a download
fails, the page tries again through its own server: `html_server.py`
fetches public addresses for it at `/fetch`. Links to worldofspectrum.net,
for example, work only that way.

## Keys

| PC | Spectrum |
|----|----------|
| letters, digits, Space, Enter | the same keys |
| Shift | CAPS SHIFT |
| Ctrl | SYMBOL SHIFT |
| Backspace | DELETE (CAPS SHIFT + 0) |
| Tab | extended mode (CAPS SHIFT + SYMBOL SHIFT) |
| Esc | BREAK (CAPS SHIFT + Space) |
| `" , . ; : + - * / = < > ( ) ? ! @ # $ % & ' _ ^` | typed with SYMBOL SHIFT for you |
| arrows, Alt | joystick: cursor keys (default), Kempston, Sinclair or QAOP (F10) |

| Key | Does |
|-----|------|
| F1 | help |
| F2 | save a snapshot (`zxsnapN.sna`) |
| F3 | load the last snapshot saved |
| F4 | open a file: type its path or a URL, Enter; in the page: the file picker |
| F5 | reset |
| F6 | next model: 48K, 128K, Pentagon (resets; a disk in the drive starts again) |
| F7 | tape play / stop |
| F8 | rewind the tape |
| F9 | turbo (runs as fast as it can, no sound) |
| F10 | joystick type |
| F11 | instant tape loading on / off |
| F12 | sound on / off |
| Shift+F12 | flicker mixing: automatic / always / never |
| Insert | the virtual keyboard window (also `-k` at start) |
| PgUp / PgDn | window scale up / down (1 to 8) |
| Home | next drawing backend |

`SAVE` in BASIC appends to `zxsaved.tap`.

## Flicker mixing

Many demos get colours the Spectrum doesn't have by alternating two
pictures on every frame: on a CRT at 50 Hz the eye mixes them. An LCD at
60 Hz only shows the flicker, so while the screen alternates, each frame is
shown mixed with the one before, as Unreal Speccy's "noflic" filter does.
It switches on by itself when most of the screen is closer to the frame two
back than to the last one (flicker effects are, even while they animate;
moving sprites and scrolling are not), and off after 30 frames without
flicker, so games are shown as they are. Shift+F12 sets it to always,
never, or back to automatic. Mixing takes about 3 ms a frame.

## Virtual keyboard

Insert (or `-k` on the command line) opens a second window with the 48K
keyboard and all its legends: the keywords, the SYMBOL SHIFT symbols in
red on the key, extended mode in green above and red below. In a page it
appears under the screen.

- Left button: the key is held while the button is down.
- CAPS SHIFT and SYMBOL SHIFT: a click latches them for the next key
  (blue); click again to let go.
- Right button: locks any key down until it is right-clicked again (red),
  for holding keys in games.

Keys pressed in any way (PC keyboard, joystick, typed text) light up.
Closing the window, or Insert again, puts it away.

## Window

PgUp and PgDn change the scale while the emulator runs (1x to 8x). A
window resized by hand, or maximized, snaps to the largest whole scale
that fits in it: a Scinc window larger than its picture would show
garbage. Home switches the drawing backend, which `-m` also sets at start:

| `-m` | Backend |
|------|---------|
| 0 | X11, plain |
| 1 | X11 shared memory (the default) |
| 2 | OpenGL |
| 3 | OpenGL with a pixel buffer object |

The runtime can change neither the scale nor the backend of a window, so
the emulator makes the window anew in the same place (the keyboard window
follows it). In a page the browser draws the picture, and the zoom buttons
above it set the scale.

## Tapes

Standard ROM blocks are loaded instantly by a trap in the ROM's LD-BYTES
routine, as FUSE does. Anything else (turbo blocks, custom loaders,
protection schemes) plays into the EAR bit in real time from a pulse list,
and the emulator runs as fast as it can until the tape stops. `-nofast` (or
F11) plays every tape in real time, with the loading stripes and sounds.
TZX blocks 10-15, 20-2B and the information blocks are supported; 18 and 19
are skipped.

## Disks

`.trd` (a TR-DOS disk image) and `.scl` (a TR-DOS file archive, made into
an 80 track double sided disk) go into drive A of a Beta 128 interface,
and TR-DOS starts from a reset with the disk's `boot` file, as FUSE's
auto-load does. With no `boot` file you get TR-DOS's `A>` prompt (`LIST`
is the K key there, `RUN "name"` runs a program).

This needs a TR-DOS ROM, which is **not** included: unlike the Spectrum
ROMs, TR-DOS has no licence that allows sharing it. Put one (16384 bytes)
in `roms/trdos.rom`; git ignores that file. The page build embeds it when
it is there. Tested with TR-DOS 6.10E.

The TR-DOS ROM appears in place of the 48 BASIC ROM when an instruction is
fetched at 3D00-3DFF (3C00-3DFF on the 48K) and goes at the first fetch
from RAM, as on the real interface. The WD1793 controller works on whole
sectors: reading, writing, read address, and write track (FORMAT) for the
sectors it writes; read track is not supported, so copy-protected disks
that read raw tracks will fail. Changes to a disk stay in memory: they are
lost when another file is opened or the emulator quits.

## Pentagon

The Pentagon 128 is the Russian 128K clone most TR-DOS software and demos
were written for: 320 lines of 224 T-states at 3.584 MHz (exactly 50
frames a second), no memory contention, no floating bus, and a longer
frame than the 128K, so effects timed for it are off on a 128K. The
standard 128K ROMs stand in for the Pentagon's own. A `.z80` snapshot
saved from a Pentagon selects it.

## Accuracy

- The Z80 core passes all 1356 tests of the FUSE Z80 test suite: every
  documented and undocumented instruction, flags including bits 3 and 5,
  MEMPTR, Q (for SCF/CCF), R, T-states, and the T-state of every memory
  and port access (the contention events the suite records).
- Memory and I/O contention: every access is timed where it happens on
  the bus and delayed while the ULA reads the screen (4000-7FFF, and the
  odd RAM banks at C000 on the 128K). Loaders and effects that count
  cycles (Speedlock, border stripes, multicolour timing) see the real
  timing.
- Frame and scanline timing of both models, interrupt length, IM 0/1/2,
  floating bus, border changes drawn at their exact T-state.
- The 128K's RS232 port reads as ready with nothing plugged in, as in FUSE,
  so 48K programs that print to the printer channel do not hang in 128
  mode.
- The paper area of a line is drawn after the CPU passed it, so attribute
  changes in the middle of a line (multicolour) show per line.
- **Not emulated:** the +2A/+3, Interface 1, the ZX Printer; for disks,
  raw track reads and the drives other than A.

On this machine a busy 128K BASIC program runs at about 5x real time
(about 4 ms per 20 ms frame).

## Native build

    ../native/build.sh ../zxspectrum/zx.cpp      # or with no arguments: all the emulators
    ../native/build/zx -48

g++ compiles the same sources as a native Linux program (SDL2), with what
Scinc provides by itself from `../native/` (see `../pcxt/README.md`,
Native build). Run it from this folder; the options are the same.

## Files

| File | What it is |
|------|------------|
| `zx.cpp` | the emulator: window, keyboard, main loop, menus |
| `zxmachine.h` | memory, paging, ULA (screen, border, ports) |
| `zxsound.h` | beeper and AY, mixed to 48 kHz stereo |
| `zxtape.h` | TAP / TZX, real-time tape, load and save traps |
| `zxsnap.h` | SNA / Z80 / SCR loading, SNA saving |
| `zxkeys.h` | the virtual keyboard window |
| `zxzip.h` | reading a file out of a `.zip` (inflate, in Scinc) |
| `zxdisk.h` | Beta 128: WD1793 controller, TRD / SCL disks, TR-DOS paging |
| `zx-nodrop.cpp` | `zx.cpp` without dropping, pasting and downloads (no libraries needed) |
| `z80.h` | the Z80 core, generated by `gen_z80.py` (do not edit) |
| `gen_z80.py` | `python3 gen_z80.py > z80.h` |
| `z80test.cpp` | runs the FUSE Z80 tests: see below |
| `fuse_tests.py` | converts FUSE's `tests.in`/`tests.expected` |
| `mktap.py` | BASIC listing to `.tap` / `.tzx` |
| `roms/` | the Amstrad ROMs (see `roms/README.md`); your `trdos.rom` |

To run the CPU tests, get the FUSE source (for example
`fuse-emulator_1.6.0+dfsg1.orig.tar.xz` from the Debian/Ubuntu archive),
then:

    python3 fuse_tests.py fuse-emulator-1.6.0+dfsg1/z80/tests > z80tests.txt
    Scinc z80test.cpp z80tests.txt

## Test options

`-q` no sound, `-f` start in turbo, `-t "text"` type text after boot
(`|` = cursor down), `-S N` save a PNG after frame N and quit, `-o file`
its name (default `zxshot.png`), `-w file` write the sound as raw stereo
doubles, `-b` print the emulation speed every 250 frames (with `-f`: how
fast it can go) and how many pictures a second are shown.

In a page, the browser shows a picture at each screen refresh (usually
60 Hz), so each picture runs the Spectrum frames that are due, up to three,
paced by the sound queue (100 ms of sound are kept queued) or, without
sound, by the clock.
