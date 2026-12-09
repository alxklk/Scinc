#!/bin/sh
# mkdemos.sh: builds disks/demos.img, a 32M hard disk for the AT and the
# 386 with FreeDOS and classic PC demos, freeware from the scene.org
# archive (they are downloaded here, not kept in the repository):
#
#   ./mkdemos.sh [work folder]
#   Scinc pcat386.cpp -hd disks/demos.img
#
# Needs curl, unzip, mtools, mkfs.fat, python3, GNU as and ld, and the
# emulator (../native/build/pcat286 if built, else Scinc pcat286.cpp): FreeDOS
# goes on the disk by its own SYS, from a copy of disks/freedos.img. From
# the FreeDOS 1.3 repository: HIMEMX (XMS) and JEMMEX (XMS and EMS), a
# choice at boot, and the mouse driver CuteMouse.
set -e
cd "$(dirname "$0")"
W=${1:-demowork}
IMG=disks/demos.img
export MTOOLS_SKIP_CHECK=1
mkdir -p "$W/zip"

SO=https://files.scene.org/get
FD=https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3
# folder  zip  where (all freeware; each keeps its own text files)
DEMOS="
MARS mars.zip demos/compilations/escape_cd/files/demos/alpha/m/mars.zip
SECOND 2ndreal.zip mirrors/hornet/demos/1993/0-9/2ndreal.zip
SECOND 2ndpatch.zip mirrors/hornet/demos/1994/0-9/2ndpatch.zip
UNREAL unreal11.zip mirrors/hornet/demos/1993/u/unreal11.zip
PANIC panic.zip mirrors/hornet/demos/1993/p/panic.zip
CD2 cd2_trn.zip mirrors/hornet/demos/1993/c/cd2_trn.zip
HEARTQ heartq.zip mirrors/hornet/demos/1994/h/heartq.zip
JUICE juice11.zip mirrors/hornet/demos/1995/j/juice11.zip
"
echo "$DEMOS" | while read d z u; do
    [ -n "$d" ] || continue
    [ -f "$W/zip/$z" ] || curl -sL -o "$W/zip/$z" "$SO/$u"
done
for p in jemm himemx ctmouse; do
    [ -f "$W/zip/$p.zip" ] || curl -sL -o "$W/zip/$p.zip" $FD/base/$p.zip
done

# the disk: 65 cylinders of 16 heads and 63 sectors, an MBR (attests/mbr.s)
# and one FAT16 partition
as --32 -o "$W/mbr.o" attests/mbr.s
ld -m elf_i386 -Ttext=0x7C00 -e _start --oformat binary -o "$W/mbr.bin" "$W/mbr.o"
python3 - "$W/mbr.bin" $IMG <<'EOF'
import sys, struct
total = 65 * 16 * 63
start = 63
img = bytearray(total * 512)
m = open(sys.argv[1], 'rb').read()
img[:len(m)] = m
def chs(l):
    c = l // (16 * 63)
    h = (l // 63) % 16
    s = l % 63 + 1
    return bytes([h, s | ((c >> 2) & 0xC0), c & 255])
img[446:462] = bytes([0x80]) + chs(start) + bytes([6]) + chs(total - 1) + struct.pack('<II', start, total - start)
img[510] = 0x55
img[511] = 0xAA
open(sys.argv[2], 'wb').write(img)
EOF
mkfs.fat -F 16 -n DEMOS --offset 63 -h 63 -g 16/63 $IMG $(( (65 * 16 * 63 - 63) / 2 )) >/dev/null
P=$IMG@@32256

# FreeDOS by SYS C: (a copy of the boot floppy: -W writes both disks)
cp disks/freedos.img "$W/fd.img"
if [ -x ../native/build/pcat286 ]; then
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ../native/build/pcat286 -q -a "$W/fd.img" -hd $IMG -W -d 2600 -k 'sys c:|' >/dev/null
else
    Scinc pcat286.cpp -q -a "$W/fd.img" -hd $IMG -W -d 2600 -k 'sys c:|' >/dev/null
fi
mdir -i $P ::KERNEL.SYS >/dev/null

(cd "$W" && rm -rf x && mkdir x && cd x && unzip -o -q ../zip/jemm.zip BIN/JEMMEX.EXE DOC/JEMM/README.TXT DOC/JEMM/ARTISTIC.TXT &&
    unzip -o -q ../zip/himemx.zip BIN/HIMEMX.EXE && unzip -o -q ../zip/ctmouse.zip BIN/CTMOUSE.EXE)
mmd -i $P ::DOS
mcopy -i $P "$W/x/BIN/JEMMEX.EXE" "$W/x/BIN/HIMEMX.EXE" "$W/x/BIN/CTMOUSE.EXE" ::DOS/
mcopy -i $P "$W/x/DOC/JEMM/README.TXT" ::DOS/JEMM.TXT
mcopy -i $P "$W/x/DOC/JEMM/ARTISTIC.TXT" ::DOS/JEMMLIC.TXT
for f in MEM.EXE MORE.EXE; do mcopy -i disks/freedos.img ::BIN/$f "$W/x/$f"; mcopy -i $P "$W/x/$f" ::DOS/$f; done

echo "$DEMOS" | while read d z u; do
    [ -n "$d" ] || continue
    mmd -i $P ::$d 2>/dev/null || true
    rm -rf "$W/x/d" && mkdir "$W/x/d"
    (cd "$W/x/d" && unzip -o -q ../../zip/$z)
    mcopy -o -i $P "$W"/x/d/* ::$d/
done

crlf() { sed 's/$/\r/' > "$W/x/$1"; mcopy -o -i $P "$W/x/$1" ::$1; }
# the boot menu: Juice and Crystal Dream 2 don't run under JEMMEX (in V86
# mode); Panic and Second Reality want EMS for the Sound Blaster's music
crlf FDCONFIG.SYS <<'EOF'
MENUDEFAULT=1,3
MENU 1 = XMS (HIMEMX): every demo; Panic and Second Reality without music
MENU 2 = XMS and EMS (JEMMEX): Panic and Second Reality with their music
1?DOS=HIGH
1?DEVICE=C:\DOS\HIMEMX.EXE
2?DOS=HIGH,UMB
2?DEVICE=C:\DOS\JEMMEX.EXE
FILES=30
BUFFERS=20
LASTDRIVE=E
SHELL=C:\COMMAND.COM C:\ /E:1024 /P=C:\AUTOEXEC.BAT
EOF
crlf AUTOEXEC.BAT <<'EOF'
@ECHO OFF
PATH C:\;C:\DOS
PROMPT $P$G
SET BLASTER=A220 I5 D1 H5 T6
CTMOUSE
TYPE C:\DEMOS.TXT
EOF
crlf DEMOS.TXT <<'EOF'
 Demos (freeware, from the scene.org archive). Type a name:
   MARS    Mars, Tim Clarke 1993: a voxel landscape; the mouse flies
           (a click on the window captures the mouse, F12 frees it)
   SECOND  Second Reality, Future Crew 1993: Assembly '93's winner
   UNREAL  Unreal 1.1, Future Crew 1993
   PANIC   Panic, Future Crew 1992
   CD2     Crystal Dream 2, Triton 1993
   HEARTQ  Heartquake, Iguana 1994
   JUICE   Juice, Psychic Link 1995
 The card is a Sound Blaster 16 at 220h, IRQ 5, DMA 1. In the setups:
 SECOND, UNREAL: Sound Blaster Pro; HEARTQ: Select sound device, Stereo
 SoundBlaster 16 ASP; CD2: SoundBlaster. PANIC and SECOND play music
 only with EMS: the boot menu's choice 2 (JUICE and CD2 need choice 1).
EOF
batch() { printf '@ECHO OFF\r\nCD \\%s\r\n%s\r\nCD \\\r\n' "$2" "$3" | (cat > "$W/x/$1.BAT"); mcopy -o -i $P "$W/x/$1.BAT" ::$1.BAT; }
batch MARS MARS MARS
batch SECOND SECOND 2NDFIX
batch UNREAL UNREAL UNREAL
batch PANIC PANIC PANIC
batch CD2 CD2 CD2
batch HEARTQ HEARTQ HEARTQ
batch JUICE JUICE JUICE
mdir -/ -i $P :: | tail -3
