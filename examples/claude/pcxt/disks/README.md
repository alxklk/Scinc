# disks/

`freedos.img` is a 360K boot floppy with programs of FreeDOS 1.3, made by
`../mkdisk.sh`: the kernel (KERNEL.SYS, 8086 build 2043), FreeCOM 0.85a
(COMMAND.COM) and in `\BIN` ATTRIB, CHOICE, DELTREE, EDIT, FC, FORMAT, MEM,
MORE and SYS, unchanged, with a boot sector of FreeDOS's and its own
FDCONFIG.SYS and AUTOEXEC.BAT.

FreeDOS is free software, mostly under the GNU General Public License
(each program says its licence; see `/BIN/*` and the packages). The
sources are at https://www.freedos.org and
https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/distributions/1.3/
(the 1.3 release; the Floppy Edition and the packages `edit` and `choice`
are what `mkdisk.sh` uses).

`music.img` is a 1.44M floppy of music for the Sound Blaster, made by
`../music/mkmusic.sh`: original pieces (FM register files, WAVs, MIDI
files) written for the emulator's tests, its two players FMPLAY and
PLAYWAV, and DOSMid 0.9.7 (Mateusz Viste, 2-clause BSD, from the FreeDOS
1.3 repository; its licence is in `DOSMID\DOSMID.TXT` on the disk). See
"The music disk" in `../README.md`.

`demos.img` (not in the repository) is a 32M hard disk of classic demos
for the 386, freeware from the scene.org archive, that `../mkdemos.sh`
downloads and writes. See "The demo disk" in `../README.md`.

Disks downloaded or dropped into the emulator are written here when you
save them (F12, W).
