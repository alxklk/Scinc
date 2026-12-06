#!/bin/sh
# Builds the AT's test programs and disks into attests/out (GNU as and ld,
# gcc, mtools, mkfs.fat; an x86-64 host for the 287's reference):
#   PMTEST.COM  protected mode and the AT's services (pmtest.s)
#   HDTEST.COM  the hard disk's ports and INT 13h (hdtest.s)
#   FPUTEST.COM the 287 against this host's x87 (gen_fputest.py: the host
#               runs the same tests first, fpuhost; its results go inside)
#   FPUCHK.COM  the 287's interrupt, environment, FSAVE (fpuchk.s)
#   PM386.COM   the 386: 32 bit protected mode, tasks, rings, paging,
#               virtual 8086 mode (pm386.s; pcat386.cpp only)
#   SBTEST.COM  the Sound Blaster: the DSP, DMA, its interrupts, the OPL
#               (sbtest.s; its sound checked by sbcheck.py)
#   MSTEST.COM  the mouse through its driver's INT 33h (mstest.s)
#   pm.img      a 1.44M floppy with them
#   hd.img      a 20M hard disk: an MBR (mbr.s), one FAT16 partition with them
# Then, from the pcxt folder:
#   Scinc pcat286.cpp -b attests/out/pm.img -d 2600 -k 'b:|pmtest|'
#   Scinc pcat286.cpp -a disks/freedos.img -hd attests/out/hd.img -W -d 2600 -k 'sys c:|'
#   Scinc pcat286.cpp -hd attests/out/hd.img -d 2600 -K 1500 -k '||pmtest|hdtest|'
#   Scinc pcat286.cpp -b attests/out/pm.img -W -d 2600 -k 'b:|fputest|fpuchk|'
#   python3 attests/fpucmp.py attests/out/fputests.txt attests/out/host.out FPU.OUT
#     (FPU.OUT: mcopy -i attests/out/pm.img ::/FPU.OUT .)
#   Scinc pcat386.cpp -b attests/out/pm.img -d 2600 -k 'b:|pm386|pmtest|'
#   Scinc pcxt.cpp -b attests/out/pm.img -d 2600 -wav xt.raw -k 'b:|sbtest|'
#   python3 attests/sbcheck.py xt.raw pro
#   Scinc pcat286.cpp -b attests/out/pm.img -d 2300 -K 1100 -wav at.raw -k 'b:|sbtest|'
#   python3 attests/sbcheck.py at.raw 16
set -e
cd "$(dirname "$0")"
mkdir -p out
# the 287's tests: on the host, then for DOS with the host's results
python3 gen_fputest.py out >/dev/null
gcc -O0 -o out/fpuhost out/fpuhost.c out/fpuhost.s 2>/dev/null
out/fpuhost out/host.out
python3 gen_fputest.py out 287 out/host.out >/dev/null
cp fpuchk.s out/
for t in pmtest hdtest pm386 sbtest mstest out/fputest out/fpuchk; do
    b=$(basename $t)
    as --32 -o out/$b.o $t.s
    ld -m elf_i386 -Ttext=0x100 -e _start --oformat binary -o out/$(echo $b | tr a-z A-Z).COM out/$b.o
done
as --32 -o out/mbr.o mbr.s
ld -m elf_i386 -Ttext=0x7C00 -e _start --oformat binary -o out/mbr.bin out/mbr.o
rm -f out/*.o out/fpuchk.s
rm -f out/pm.img
mformat -C -f 1440 -i out/pm.img ::
mcopy -i out/pm.img out/PMTEST.COM out/HDTEST.COM out/FPUTEST.COM out/FPUCHK.COM out/PM386.COM out/SBTEST.COM out/MSTEST.COM ::/
# 40 cylinders, 16 heads, 63 sectors; the partition from sector 63
python3 - <<'PY'
import struct
C, H, S = 40, 16, 63
total = C * H * S
img = bytearray(total * 512)
m = open('out/mbr.bin', 'rb').read()
img[:len(m)] = m
def chs(l):
    c = l // (H * S); h = (l // S) % H; s = l % S + 1
    return bytes([h, (s & 63) | ((c >> 2) & 0xC0), c & 255])
start = 63
img[446:462] = bytes([0x80]) + chs(start) + bytes([6]) + chs(total - 1) + struct.pack('<II', start, total - start)
img[510] = 0x55
img[511] = 0xAA
open('out/hd.img', 'wb').write(img)
PY
mkfs.fat -F 16 -n SCINCHD --offset 63 -h 63 -g 16/63 out/hd.img $(( (40320 - 63) / 2 )) >/dev/null
mcopy -i out/hd.img@@32256 out/PMTEST.COM out/HDTEST.COM out/FPUTEST.COM out/FPUCHK.COM ::/
echo "attests/out: PMTEST.COM HDTEST.COM PM386.COM FPUTEST.COM FPUCHK.COM SBTEST.COM MSTEST.COM pm.img hd.img"
