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

Disks downloaded or dropped into the emulator are written here when you
save them (F12, W).
