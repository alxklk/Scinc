# ROMs

| File | What |
|------|------|
| `basic_generic.rom` | MEGA65 Open ROMs: BASIC ($A000-$BFFF) |
| `kernal_generic.rom` | MEGA65 Open ROMs: KERNAL ($E000-$FFFF) |
| `chargen_openroms.rom` | MEGA65 Open ROMs: character set (the default) |
| `chargen_pxlfont_2.3.rom` | MEGA65 Open ROMs: the PXLfont character set |

Copied from <https://github.com/MEGA65/open-roms> (commit ad178dbe,
folder `bin/`). The Open ROMs are a free reimplementation of the C64's
ROMs, licensed under the LGPL-3 (see that repository's `COPYING` and
`LICENSE`). Their BASIC is unfinished: programs can be listed, loaded and
run, but much of BASIC V2 is missing (numeric variables, for example), so
most BASIC programs fail with them. Machine code programs that use only the
KERNAL's documented entry points generally work.

## The original ROMs

The emulator uses the original Commodore ROMs when this folder has all
three of these (`-r` ignores them):

| File | Size | What |
|------|------|------|
| `basic.rom` | 8 KB | BASIC V2 (901226-01) |
| `kernal.rom` | 8 KB | KERNAL (901227-03) |
| `chargen.rom` | 4 KB | character ROM (901225-01) |

They are copyright Commodore (now held by Cloanto) and have no licence that
allows sharing them, so they aren't included; `../.gitignore` keeps them
out of git. The VICE emulator's source tarball has them under
`data/C64/` as `basic-901226-01.bin`, `kernal-901227-03.bin` and
`chargen-901225-01.bin`.

## The 1541 drive's ROM

`1541.rom` (16 KB, the 1541's DOS: 325302-01 and 901229-05) makes the
emulator run a real 1541 drive on the serial bus, for programs with fast
loaders or drive code. Without it there is no drive, and only LOADs through
the KERNAL work (they read the `.d64` directly). Like the C64's ROMs it is
Commodore's, so it isn't included and `../.gitignore` keeps it out of git.
The VICE source tarball has it as `data/DRIVES/dos1541-325302-01+901229-05.bin`.
