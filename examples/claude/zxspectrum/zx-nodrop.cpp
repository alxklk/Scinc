// zx-nodrop.cpp - the emulator without dropping, pasting and downloading,
// so without the helper libraries ../drop and ../net: for a checkout where
// they aren't built, or systems they don't support (Windows, Mac).
//
//   Scinc zx-nodrop.cpp [-48|-128] [-s scale] [-nofast] [file]
#define ZX_NODROP
#include "zx.cpp"
