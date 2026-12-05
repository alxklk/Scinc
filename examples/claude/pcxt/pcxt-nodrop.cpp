// pcxt-nodrop.cpp - the emulator without dropping, pasting and downloading,
// so without the helper libraries ../drop and ../net: for a checkout where
// they aren't built, or systems they don't support.
//
//   Scinc pcxt-nodrop.cpp [-a disk.img] [-b disk.img] [-s scale] [-f] [-q]
#define PC_NODROP
#include "pcxt.cpp"
