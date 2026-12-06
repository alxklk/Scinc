// pcat286.cpp - an IBM PC/AT-like machine: an 80286 at 6, 8 or 10 MHz with
// protected mode, 640K and 3M of extended memory (the A20 gate), the AT's
// second interrupt controller, 8042 keyboard controller and CMOS clock; the
// PC/XT emulator's VGA (or CGA), floppy drives, speaker, mouse and Sound
// Blaster (a Sound Blaster 16 here, with the AT's second DMA controller for
// its 16 bit sound). GLaBIOS (an XT BIOS) boots it, with a BIOS extension
// for the AT's services (pcat.h),
// an AT hard disk (pchd.h) and an 80287 coprocessor (fpu287.h).
//
//   Scinc pcat286.cpp [-a disk] [-b disk] [-hd image] [-s scale] [-286 MHz] [-cga] [-sb none|pro|16] [-f] [-q] [-W] [-nofpu]
//
// The rest as pcxt.cpp: see README.md.
#define PCAT
#include "pcxt.cpp"
