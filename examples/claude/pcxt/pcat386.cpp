// pcat386.cpp - an IBM PC/AT-like machine with an 80386: the 386's real
// mode, protected mode (16 and 32 bit), paging and virtual 8086 mode, at
// 16, 25 or 33 MHz, with 640K and 15M of extended memory (the A20 gate);
// otherwise pcat286.cpp's AT: the second interrupt controller, the 8042,
// the CMOS clock, VGA (or CGA), floppy drives, an AT hard disk, the
// speaker, a coprocessor, the mouse and a Sound Blaster 16. The CPU core is cpu386.h (gen_386.py).
//
//   Scinc pcat386.cpp [-a disk] [-b disk] [-hd image] [-s scale] [-386 MHz] [-cga] [-sb none|pro|16] [-f] [-q] [-W] [-nofpu]
//
// The rest as pcxt.cpp: see README.md. It builds natively too (build.sh).
#define PCAT
#define CPU386
#include "pcxt.cpp"
