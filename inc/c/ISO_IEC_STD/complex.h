// ASCII C99 TAB4 LF
// Docutitle: ISO C Complex Arithmetic
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

#ifndef UNISYM_ISO_COMPLEX_H
#define UNISYM_ISO_COMPLEX_H

#ifdef _DEV_MGC
#define complex _Complex
#define _Complex_I __builtin_complex(0.0F, 1.0F)
#define I _Complex_I
#define crealf(value) __builtin_creal((float _Complex)(value))
#define creal(value) __builtin_creal((double _Complex)(value))
#define creall(value) __builtin_creal((long double _Complex)(value))
#define cimagf(value) __builtin_cimag((float _Complex)(value))
#define cimag(value) __builtin_cimag((double _Complex)(value))
#define cimagl(value) __builtin_cimag((long double _Complex)(value))
#else
#include "../number.h"
#endif

#endif
