#!/bin/sh
# mkmusic.sh: builds disks/music.img, a 1.44M floppy of music for the Sound
# Blaster (pcsb.h, pcopl.h): our own pieces and players, and DOSMid.
#
#   music/mkmusic.sh [work folder]
#
# Needs python3 with numpy, GNU as and ld, curl, unzip, mtools, mkfs.fat.
# gen_music.py writes the pieces, fmplay.s and playwav.s are assembled,
# and DOSMid 0.9.7 (Mateusz Viste, 2-clause BSD) comes from the FreeDOS 1.3
# repository into the work folder (default music/work).
set -e
cd "$(dirname "$0")"
W=${1:-work}
O=out
IMG=../disks/music.img
export MTOOLS_SKIP_CHECK=1
mkdir -p "$W" $O

python3 gen_music.py $O
for p in fmplay playwav; do
    as --32 -o $O/$p.o $p.s
    ld -m elf_i386 -Ttext=0x100 -e _start --oformat binary -o $O/$(echo $p | tr a-z A-Z).COM $O/$p.o
    rm $O/$p.o
done

FD=https://www.ibiblio.org/pub/micro/pc-stuff/freedos/files/repositories/1.3
[ -f "$W/dosmid.zip" ] || curl -sL -o "$W/dosmid.zip" $FD/sound/dosmid.zip
(cd "$W" && unzip -o -q dosmid.zip SOUND/DOSMID/DOSMID.EXE SOUND/DOSMID/DOSMID.TXT)

# the text files, with DOS line ends
crlf() { sed 's/$/\r/' > "$1"; }
crlf $O/README.TXT <<'EOF'
Music for the Sound Blaster (the PC/XT and AT emulators' pcsb.h, pcopl.h)

First tell the programs where the card is (the emulators' card is at
220h, IRQ 5, DMA 1, the 16's 16 bit DMA 5):
  SET BLASTER=A220 I5 D1 T4          a Sound Blaster Pro (the XT)
  SET BLASTER=A220 I5 D1 H5 T6       a Sound Blaster 16 (the AT)
Any key stops a piece. PLAYALL.BAT plays them all.

The FM synthesizer (an AdLib, an OPL2, or the OPL3 of a Pro 2 or 16):
  FMPLAY LANTERN.FM    "Lantern Road": six voices and the rhythm mode's
                       drums on the OPL2 (58 s)
  FMPLAY TWOROOMS.FM   "Two Rooms": the OPL3's stereo, a four operator
                       lead, its waveforms (41 s)
Digital sound, by DMA (8 s each):
  PLAYWAV RAIN8.WAV    8 bit mono 22050 Hz: any Sound Blaster
  PLAYWAV RAIN8S.WAV   8 bit stereo: a Pro or 16
  PLAYWAV RAIN16.WAV   16 bit stereo: a 16 (a Pro plays it as 8 bit, but
                       an XT can't read a floppy that fast)
General MIDI, played on the FM chip by DOSMid:
  DOSMID\DOSMID /NOXMS /OPL LANTERN.MID
  DOSMID\DOSMID /NOXMS /OPL TWOROOMS.MID

The pieces are original, written for these tests (gen_music.py in the
emulator's music folder makes them all). DOSMid is by Mateusz Viste,
2-clause BSD (DOSMID\DOSMID.TXT), from the FreeDOS 1.3 repository.
EOF
crlf $O/PLAYALL.BAT <<'EOF'
@ECHO OFF
FMPLAY LANTERN.FM
FMPLAY TWOROOMS.FM
PLAYWAV RAIN8.WAV
PLAYWAV RAIN8S.WAV
PLAYWAV RAIN16.WAV
DOSMID\DOSMID /NOXMS /OPL LANTERN.MID
DOSMID\DOSMID /NOXMS /OPL TWOROOMS.MID
EOF

# an empty 1.44M FAT12 disk
rm -f $IMG
mkfs.fat -C -F 12 -n MUSIC -i 20261206 $IMG 1440 >/dev/null
mcopy -i $IMG $O/README.TXT $O/PLAYALL.BAT $O/FMPLAY.COM $O/PLAYWAV.COM ::
mcopy -i $IMG $O/LANTERN.FM $O/TWOROOMS.FM $O/LANTERN.MID $O/TWOROOMS.MID ::
mcopy -i $IMG $O/RAIN8.WAV $O/RAIN8S.WAV $O/RAIN16.WAV ::
mmd -i $IMG ::DOSMID
mcopy -i $IMG "$W/SOUND/DOSMID/DOSMID.EXE" "$W/SOUND/DOSMID/DOSMID.TXT" ::DOSMID/
mdir -/ -i $IMG ::
