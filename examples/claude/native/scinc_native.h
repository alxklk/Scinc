// Force-included (g++ -include) before a Scinc program's sources in the native
// build (build.sh). It gives what the Scinc interpreter provides by itself,
// and makes the C++ the sources are written in mean what it means in Scinc.
#ifndef SCINC_NATIVE_H
#define SCINC_NATIVE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>

#define __SCINC_NATIVE__ 1
// drop.h and http.h then declare their functions (a [[scinc::dynlink]]
// declaration is an ordinary one to g++); sdl_native.cpp and
// http_native.cpp define them
#ifndef __SCINC__
#define __SCINC__ 1
#endif

// Scinc's own functions
double Time();          // seconds since the start
void Wait(double s);    // sleeps s seconds

// Scinc's float is double: the sources compute as they do there. The
// system headers come before this.
#define float double

#endif
