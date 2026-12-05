#!/bin/sh
# mkdisk.sh: builds disks/freedos.img, a 360K FreeDOS boot floppy for the
# PC/XT emulator, from FreeDOS 1.3 (GPL; https://www.freedos.org).
#
#   ./mkdisk.sh [work folder]
#
# Needs curl, unzip, mtools and mkfs.fat. Downloads the FreeDOS 1.3 Floppy
# Edition (21 MB) and three packages into the work folder (default
# ./fdwork), then makes a 360K disk with the FreeDOS boot sector, the 8086
# kernel, COMMAND.COM, a few tools in \BIN and simple start-up files.
set -e
W=${1:-fdwork}
OUT=disks/freedos.img
export MTOOLS_SKIP_CHECK=1
mkdir -p "$W" disks
FD=https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files
[ -f "$W/FD13-FloppyEdition.zip" ] || curl -sL -o "$W/FD13-FloppyEdition.zip" $FD/distributions/1.3/official/FD13-FloppyEdition.zip
for p in edit choice; do
    [ -f "$W/$p.zip" ] || curl -sL -o "$W/$p.zip" $FD/repositories/1.3/base/$p.zip
done
(cd "$W" && unzip -o -q FD13-FloppyEdition.zip 720k/x86BOOT.img && unzip -o -q edit.zip BIN/EDIT.EXE BIN/EDIT.HLP && unzip -o -q choice.zip BIN/CHOICE.EXE)
BOOT="$W/720k/x86BOOT.img"

# an empty 360K FAT12 disk: 2 sides, 9 sectors, 40 cylinders, media FD
rm -f $OUT
mkfs.fat -C -F 12 -f 2 -r 112 -s 2 -S 512 -h 0 -g 2/9 -M 0xFD -n FREEDOS -i 20261204 $OUT 360 >/dev/null
# the FreeDOS boot code (after the BIOS parameter block, 3Eh..1FFh)
dd if="$BOOT" of=$OUT bs=1 skip=62 seek=62 count=450 conv=notrunc 2>/dev/null

for f in KERNEL.SYS; do mcopy -i "$BOOT" ::$f "$W/$f"; done
for f in COMMAND.COM ATTRIB.COM DELTREE.COM FC.EXE MEM.EXE MORE.EXE SYS.COM FORMAT.EXE; do
    mcopy -o -i "$BOOT" ::/FREEDOS/BIN/$f "$W/$f"
done
mcopy -i $OUT "$W/KERNEL.SYS" ::KERNEL.SYS
mcopy -i $OUT "$W/COMMAND.COM" ::COMMAND.COM
mmd -i $OUT ::BIN
for f in ATTRIB.COM DELTREE.COM FC.EXE MEM.EXE MORE.EXE SYS.COM FORMAT.EXE; do
    mcopy -i $OUT "$W/$f" ::BIN/$f
done
mcopy -i $OUT "$W/BIN/EDIT.EXE" ::BIN/EDIT.EXE
mcopy -i $OUT "$W/BIN/EDIT.HLP" ::BIN/EDIT.HLP
mcopy -i $OUT "$W/BIN/CHOICE.EXE" ::BIN/CHOICE.EXE

printf 'FILES=20\r\nBUFFERS=10\r\nLASTDRIVE=E\r\nSHELL=A:\\COMMAND.COM A:\\ /E:512 /P=A:\\AUTOEXEC.BAT\r\n' > "$W/FDCONFIG.SYS"
printf '@ECHO OFF\r\nPATH A:\\;A:\\BIN\r\nPROMPT $P$G\r\nECHO.\r\nECHO FreeDOS 1.3 on an IBM PC/XT. A few tools are in A:\\BIN (EDIT, MEM, MORE...).\r\nECHO Put a program disk in B: with F12 B, then type B: and DIR.\r\nECHO.\r\n' > "$W/AUTOEXEC.BAT"
mcopy -i $OUT "$W/FDCONFIG.SYS" ::FDCONFIG.SYS
mcopy -i $OUT "$W/AUTOEXEC.BAT" ::AUTOEXEC.BAT
mdir -/ -i $OUT ::
