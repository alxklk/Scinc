// in include_path/sub/: "../ip_b.h" is include_path/ip_b.h (guarded)
#ifndef IP_C_H
#define IP_C_H
#include "../ip_b.h"
int C=B*15;
#endif
