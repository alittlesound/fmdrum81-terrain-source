// Windows (MSVC) port: MSVC has no GCC __attribute__ (stmlib's IN_RAM section placement on the hardware, empty in
// these builds anyway). Nothing here changes what the code computes. Force-included (/FI) with MSVC by
// CMakeLists.txt and the Windows engine tests; with any other compiler it does nothing.
#pragma once
#if defined(_MSC_VER) && !defined(__clang__)
#define __attribute__(x)
#endif
