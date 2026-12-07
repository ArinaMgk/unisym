// ASCII C99 TAB4 CRLF
// Docutitle: (Common) Basic Types and Characters of the Machine
// Codifiers: @dosconio: 20240423 ~ 20240423
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0
// Descripts: This file is supplementary for C/C++, while Magice builds these in.
/*
	Copyright 2023 ArinaMgk

	Licensed under the Apache License, Version 2.0 (the "License");
	you may not use this file except in compliance with the License.
	You may obtain a copy of the License at

	http://www.apache.org/licenses/LICENSE-2.0
	http://unisym.org/license.html

	Unless required by applicable law or agreed to in writing, software
	distributed under the License is distributed on an "AS IS" BASIS,
	WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
	See the License for the specific language governing permissions and
	limitations under the License.
*/

#ifndef _INC_ARCHITECTURE
#define _INC_ARCHITECTURE

enum Architecture_t // for instruction sets
{
	Architecture_RISCV32 = 0x1032,
	Architecture_RISCV64 = 0x1064,
	
	Architecture_ARM = 0x2032,
	Architecture_ARM64 = 0x2064,

	Architecture_x86 = 0x8632,
	Architecture_x86_64 = 0x8664,

	Architecture_MIPS,
	Architecture_MIPS64,

	Architecture_POWERPC64,
	Architecture_POWERPC32,

	Architecture_SPARC64,
	Architecture_SPARC32,
	//
	Architecture_Unknown
};
enum Architecture_ARMv_t {
	Archit_ARM_v1,// ARM1
	Archit_ARM_v2,// ARM2 ARM3
	Archit_ARM_v3,// ARM6,ARM7
	Archit_ARM_v4,// StrongARM ARM7TDMI ARM9TDMI
	Archit_ARM_v5,// ARM7EJ ARM9E ARM10E XScale
	Archit_ARM_v6,// ARM11 Cortex-M
	Archit_ARM_v7,// Cortex-{A M R}
	Archit_ARM_v8//
};


// If no host-environment will be used, you can define __BITS__ by yourself.
#if defined(__BITS__) && defined(__ARCH__)
	//
#elif defined(_Win16)
	#undef _WinNT
	#define _WinNT 16
	#define __ARCH__ "x86"
	#define __ARCH_ENUM__ Architecture_x86
	#define __ARCH_CODE__ 0x8616
	#ifndef _ARC_x86
		#define _ARC_x86 0
		#endif
	#define __BITS__ 16
#elif defined(_Win32) || defined(_Linux32)
	// "_WIN32" is for many Windows Series but just 32-bit
	#ifdef _Win32
	#undef _WinNT // if this cause warnings, add `#ifdef` more.
	#define _WinNT 32
	#elif defined(_Linux32)
	#undef _Linux
	#define _Linux 32
	#endif
	//
	#define __ARCH__ "x86"
	#define __ARCH_ENUM__ Architecture_x86
	#define __ARCH_CODE__ 0x8632
	#ifndef _ARC_x86
		#define _ARC_x86 0
		#endif
	#define __BITS__ 32
#elif defined(_Win64) || defined(_Linux64)
	#ifdef _Win64
	#undef _WinNT
	#define _WinNT 64
	#define _Intelx86o64_Windows_64 //{TEMP}
	#elif defined(_Linux64)
	#undef _Linux
	#define _Linux 64
	#endif
	#define __ARCH__ "x86"
	#define __ARCH_ENUM__ Architecture_x86_64
	#define __ARCH_CODE__ 0x8664
	#ifndef _ARC_x64
		#define _ARC_x64 0
		#endif
	#define __BITS__ 64

//
// [Special for Mecocoa]
#elif (defined(_MCCA) && _MCCA==0x8664) || (defined(_ACCM) && _ACCM==0x8664)// defined(_ARC_x64)
	#define _Intelx64_Mcca_64
	#define __ARCH__ "x86"
	#define __ARCH_ENUM__ Architecture_x86_64
	#define __ARCH_CODE__ 0x8664
	#ifndef _ARC_x64
		#define _ARC_x64 1
		#endif
	#define __BITS__ 64
#elif (defined(_MCCA) && _MCCA==0x8632) || (defined(_ACCM) && _ACCM==0x8632)// defined(_ARC_x86)
	#define _Intelx86_Mcca_32
	#define __ARCH__ "x86"
	#define __ARCH_ENUM__ Architecture_x86
	#define __ARCH_CODE__ 0x8632
	#ifndef _ARC_x86
		#define _ARC_x86 5
		#endif
	#define __BITS__ 32
/*	
#elif defined(_MCCA) && _MCCA==0x8616 //--> _KASHA (Real16) but _MCCA
	#define _Intelx86_Mcca_16
	#define __ARCH__ Architecture_x86
	#ifndef _ARC_x86
		#define _ARC_x86 1
		#endif
	#define __BITS__ 16
*/
#elif defined(_OPT_ARM32)
	#define __ARCH__ "arm32"
	#define __ARCH_ENUM__ Architecture_ARM
	#define __ARCH_CODE__ 0x2032
	#define _ARC_ARM_32
	#define __BITS__ 32
#elif defined(_OPT_ARM64)
	#define __ARCH__ "arm64"
	#define __ARCH_ENUM__ Architecture_ARM64
	#define __ARCH_CODE__ 0x2064
	#define _ARC_ARM_64
	#define __BITS__ 64
#elif defined(_OPT_RISCV32)
	#define __ARCH__ "riscv"
	#define __ARCH_ENUM__ Architecture_RISCV32
	#define __ARCH_CODE__ 0x1032
	#define _ARC_RISCV_32
	#define __BITS__   32
#elif defined(_OPT_RISCV64)
	#define __ARCH__ "riscv"
	#define __ARCH_ENUM__ Architecture_RISCV64
	#define __ARCH_CODE__ 0x1064
	#define _ARC_RISCV_64
	#define __BITS__   64
#endif
// ---- ---- ---- ---- stdint.h fixed ---- ---- ---- ----
#if defined(_STDINT) || defined(_STDINT_H_) || defined(_STDINT_H)
	#define _INC_DEPEND_STDINT
#endif
// ---- ---- ---- ---- limits.h fixed ---- ---- ---- ----
#if defined(_INC_LIMITS) || defined(_LIMITS_H___)
	#define _INC_DEPEND_LIMITS
#endif
// ---- ---- ---- ---- stddef.h fixed ---- ---- ---- ----
#if defined(_INC_STDDEF) || defined(_STDDEF_H) || defined(_STDDEF_H_) || defined(__stddef_h)
	#define _INC_DEPEND_STDDEF
#endif
// ---- ---- ---- ---- specific ---- ---- ---- ----

// ---- ---- (s)intN_t series ---- ----
// `long int` measures sometimes 32 and sometimes 64, as example, so it is necessary to add host for compilers except Magice, which is also a customizable linear language.
#if defined(__UINT64_TYPE__) // stdint
#define _INC_STDINTS_DEFINED
typedef __INT8_TYPE__   int8_t;
typedef __UINT8_TYPE__  uint8_t;
typedef __INT16_TYPE__  int16_t;
typedef __UINT16_TYPE__ uint16_t;
typedef __INT32_TYPE__  int32_t;
typedef __UINT32_TYPE__ uint32_t;
typedef __INT64_TYPE__  int64_t;
typedef __UINT64_TYPE__ uint64_t;
#endif
#if defined(__SIZE_TYPE__) // stddef
#define _INC_STDSIZE_DEFINED
typedef __SIZE_TYPE__    size_t;
typedef __PTRDIFF_TYPE__ ptrdiff_t;
typedef __INTPTR_TYPE__ intptr_t;
typedef __UINTPTR_TYPE__ uintptr_t;
#endif

// ---- ---- least and fast series ---- ----
#if !defined(_DEV_MSVC) && !defined(_DEV_KEIL)
	#if defined(__INT_LEAST8_TYPE__)
		typedef __INT_LEAST8_TYPE__ int_least8_t;
	#else
		typedef int8_t int_least8_t;
	#endif
	#if defined(__INT_FAST8_TYPE__)
		typedef __INT_FAST8_TYPE__ int_fast8_t;
	#else
		typedef int8_t int_fast8_t;
	#endif
	#if defined(__UINT_LEAST8_TYPE__)
		typedef __UINT_LEAST8_TYPE__ uint_least8_t;
	#else
		typedef uint8_t uint_least8_t;
	#endif
	#if defined(__UINT_FAST8_TYPE__)
		typedef __UINT_FAST8_TYPE__ uint_fast8_t;
	#else
		typedef uint8_t uint_fast8_t;
	#endif

	#if defined(__INT_LEAST16_TYPE__)
		typedef __INT_LEAST16_TYPE__ int_least16_t;
	#else
		typedef int16_t int_least16_t;
	#endif
	#if defined(__INT_FAST16_TYPE__)
		typedef __INT_FAST16_TYPE__ int_fast16_t;
	#elif defined(__GNUC__) || defined(__clang__)
		typedef short int_fast16_t;
	#else
		typedef int int_fast16_t;
	#endif
	#if defined(__UINT_LEAST16_TYPE__)
		typedef __UINT_LEAST16_TYPE__ uint_least16_t;
	#else
		typedef uint16_t uint_least16_t;
	#endif
	#if defined(__UINT_FAST16_TYPE__)
		typedef __UINT_FAST16_TYPE__ uint_fast16_t;
	#elif defined(__GNUC__) || defined(__clang__)
		typedef unsigned short uint_fast16_t;
	#else
		typedef unsigned uint_fast16_t;
	#endif

	#if defined(__INT_LEAST32_TYPE__)
		typedef __INT_LEAST32_TYPE__ int_least32_t;
	#else
		typedef int32_t int_least32_t;
	#endif
	#if defined(__INT_FAST32_TYPE__)
		typedef __INT_FAST32_TYPE__ int_fast32_t;
	#else
		typedef int32_t int_fast32_t;
	#endif
	#if defined(__UINT_LEAST32_TYPE__)
		typedef __UINT_LEAST32_TYPE__ uint_least32_t;
	#else
		typedef uint32_t uint_least32_t;
	#endif
	#if defined(__UINT_FAST32_TYPE__)
		typedef __UINT_FAST32_TYPE__ uint_fast32_t;
	#else
		typedef uint32_t uint_fast32_t;
	#endif

	#if defined(__INT_LEAST64_TYPE__)
		typedef __INT_LEAST64_TYPE__ int_least64_t;
	#else
		typedef int64_t int_least64_t;
	#endif
	#if defined(__INT_FAST64_TYPE__)
		typedef __INT_FAST64_TYPE__ int_fast64_t;
	#else
		typedef int64_t int_fast64_t;
	#endif
	#if defined(__UINT_LEAST64_TYPE__)
		typedef __UINT_LEAST64_TYPE__ uint_least64_t;
	#else
		typedef uint64_t uint_least64_t;
	#endif
	#if defined(__UINT_FAST64_TYPE__)
		typedef __UINT_FAST64_TYPE__ uint_fast64_t;
	#else
		typedef uint64_t uint_fast64_t;
	#endif

	#if defined(__INTMAX_TYPE__)
		typedef __INTMAX_TYPE__ intmax_t;
	#else
		typedef int64_t intmax_t;
	#endif
	#if defined(__UINTMAX_TYPE__)
		typedef __UINTMAX_TYPE__ uintmax_t;
	#else
		typedef uint64_t uintmax_t;
	#endif
#endif


/*
#if defined(_INC_DEPEND_STDINT) || defined(_INC_DEPEND_LIMITS) || defined(_INC_DEPEND_STDDEF)
	// do nothing. We would better include UNISYM at the beginning of the document.
	#ifndef _INC_DEPEND_STDINT
	#define _INC_DEPEND_STDINT
	#include <stdint.h>
	#endif
	#ifndef _INC_DEPEND_LIMITS
	#define _INC_DEPEND_LIMITS
	#include <limits.h>
	#endif
	#ifndef _INC_DEPEND_STDDEF
	#define _INC_DEPEND_STDDEF
	#include <stddef.h>
	#endif
*/
#ifdef _DEV_MGC
	// Magice has native macro: __ARCH__, __ARCH_*__
	#if sizeof(int) == 2 // old : __SIZEOF_INT__
	#define INT_MIN  INT16_MIN
	#define INT_MAX  INT16_MAX
	#define UINT_MAX UINT16_MAX
	#elif sizeof(int) == 4
	#define INT_MIN  INT32_MIN
	#define INT_MAX  INT32_MAX
	#define UINT_MAX UINT32_MAX
	#endif

	#if sizeof(long) == 4
	#define LONG_MIN  INT32_MIN
	#define LONG_MAX  INT32_MAX
	#define ULONG_MAX UINT32_MAX
	#elif sizeof(long) == 8
	#define LONG_MIN  INT64_MIN
	#define LONG_MAX  INT64_MAX
	#define ULONG_MAX UINT64_MAX
	#endif

	#if sizeof(long long) == 8
	#define LLONG_MIN  INT64_MIN
	#define LLONG_MAX  INT64_MAX
	#define ULLONG_MAX UINT64_MAX
	#endif


#elif (defined(_MCCA) && _MCCA==0x8632) || (defined(_ACCM) && _ACCM==0x8632)
#include "../architect/arcx86.h"
#elif (defined(_MCCA) && _MCCA==0x8664) || (defined(_ACCM) && _ACCM==0x8664)
	#include "../architect/arcx64_mcca.h"
#elif defined(_Intelx86o64_Windows_64)
	#include "../architect/arcx64_win64.h"
#elif defined(_MCU_Intel8051)
	#include "../architect/arcintel_8051.h"
	#define __BITS__ 8
	#define __ARCH__ Architecture_Unknown
#elif defined(_OPT_RISCV64) || defined(_MCCA) && _MCCA==0x1064
	#define __BITS__ 64
	#include "../architect/arcriscv.h"
#elif defined(_OPT_RISCV32) || defined(_MCCA) && _MCCA==0x1032
	#define __BITS__ 32
	#include "../architect/arcriscv.h"
#else // if unknown architecture, UNISYM will not define any
	#define _INC_DEPEND_STDINT
	#include <stdint.h> // try
	#define _INC_DEPEND_LIMITS
	#include <limits.h> // try
	#define _INC_DEPEND_STDDEF
	#include <stddef.h> // try
	#ifndef __ARCH__
		#define __ARCH__ Architecture_Unknown
	#endif
#endif


#ifndef _INC_DEPEND_STDINT
#ifndef INT8_MIN
	#define INT8_MIN (-128)
	#define INT8_MAX 127
	#define UINT8_MAX 255
#endif
#ifndef INT16_MIN
	#define INT16_MIN (-32768)
	#define INT16_MAX 32767
	#define UINT16_MAX 65535
#endif
#ifndef INT32_MIN
	#define INT32_MIN (-2147483647 - 1)
	#define INT32_MAX 2147483647
	#define UINT32_MAX 0xffffffffU
#endif
#ifndef INT64_MIN
	#define INT64_MIN  (-9223372036854775807LL - 1)
	#define INT64_MAX 9223372036854775807LL
	#define UINT64_MAX 0xffffffffffffffffULL
#endif
#endif
#ifndef INT_LEAST8_MIN // ...
	#define INT_LEAST8_MIN INT8_MIN
	#define INT_LEAST8_MAX INT8_MAX
	#define UINT_LEAST8_MAX UINT8_MAX
	#define INT_FAST8_MIN INT8_MIN
	#define INT_FAST8_MAX INT8_MAX
	#define UINT_FAST8_MAX UINT8_MAX

	#define INT_LEAST16_MIN INT16_MIN
	#define INT_LEAST16_MAX INT16_MAX
	#define UINT_LEAST16_MAX UINT16_MAX
	#define INT_FAST16_MIN INT16_MIN
	#define INT_FAST16_MAX INT16_MAX
	#define UINT_FAST16_MAX UINT16_MAX

	#define INT_LEAST32_MIN INT32_MIN
	#define INT_LEAST32_MAX INT32_MAX
	#define UINT_LEAST32_MAX UINT32_MAX
	#define INT_FAST32_MIN INT32_MIN
	#define INT_FAST32_MAX INT32_MAX
	#define UINT_FAST32_MAX UINT32_MAX

	#define INT_LEAST64_MIN INT64_MIN
	#define INT_LEAST64_MAX INT64_MAX
	#define UINT_LEAST64_MAX UINT64_MAX
	#define INT_FAST64_MIN INT64_MIN
	#define INT_FAST64_MAX INT64_MAX
	#define UINT_FAST64_MAX UINT64_MAX

	#define INTPTR_MIN INT64_MIN
	#define INTPTR_MAX INT64_MAX
	#define UINTPTR_MAX UINT64_MAX

	#define INTMAX_MIN INT64_MIN
	#define INTMAX_MAX INT64_MAX
	#define UINTMAX_MAX UINT64_MAX
	
	#ifndef SIG_ATOMIC_MIN // ...
	#define SIG_ATOMIC_MIN INT32_MIN
	#define SIG_ATOMIC_MAX INT32_MAX
	#endif
#endif

#ifndef _INC_DEPEND_LIMITS
#define CHAR_BIT 8 // Arina Covenant
#define SCHAR_MIN   (-127) // -128 is a trap representation so it does not appear here. --Alice said.
#define SCHAR_MAX +127
#define UCHAR_MAX 0xff
#if 1 //{TEMP}
#define CHAR_MIN    SCHAR_MIN
#define CHAR_MAX    SCHAR_MAX
#else
#define CHAR_MIN    0
#define CHAR_MAX    UCHAR_MAX
#endif
// Think short or word is uint16_t
#define SHRT_MIN      (-SHRT_MAX) // aka (-32767) // (-32768)
#define SHRT_MAX      32767
#define USHRT_MAX     0xffff

#ifndef MB_LEN_MAX
	#define MB_LEN_MAX 5
#endif

#endif

#ifndef _INC_DEPEND_STDDEF
#ifndef NULL
	#if defined(_INC_CPP) || defined(__cplusplus)
	#define NULL 0
	#else
	#define NULL ((void*)0)
	#endif
#endif
#if defined(__GNUC__) || defined(__clang__)
#define offsetof(s,m) __builtin_offsetof(s, m)
#else
#define offsetof(s,m) ((size_t)&(((s*)0)->m))
#endif
#endif

#if !defined(__BITS__) && !defined(SIZE_MAX)
	#if SIZE_MAX==0xFFFF
		#define __BITS__ 16 
	#elif SIZE_MAX==0xFFFFFFFF
		#define __BITS__ 32
	#elif SIZE_MAX==0xFFFFFFFFFFFFFFFF
		#define __BITS__ 64
	#elif SIZE_MAX==0xFF
		#define __BITS__ 8
	#endif
	#endif

// STDINT.H
	#if !defined(_STDINT)
		#define _STDINT // for MSVC
	#endif
	#if !defined(_STDINT_H_)
		#define _STDINT_H_ // for GCC
	#endif
	#if !defined(_STDINT_H)
		#define _STDINT_H // for GCC
	#endif
// LIMITS.H
	#if !defined(_INC_LIMITS)
		#define _INC_LIMITS // for MSVC
	#endif
	#if !defined(_LIMITS_H___)
		#define _LIMITS_H___ // for GCC
	#endif
// STDDEF.H
	#if !defined(_INC_STDDEF)
		#define _INC_STDDEF // for MSVC
	#endif
	#if !defined(_STDDEF_H)
		#define _STDDEF_H // for GCC
	#endif
	#if !defined(_STDDEF_H_)
		#define _STDDEF_H_ // for GCC
	#endif
	#if !defined(__stddef_h)
		#define __stddef_h // for Keil MDK
	#endif

#if __BITS__ == 16
	#define __BIT_STR__ "16"
#elif __BITS__ == 32
	#define __BIT_STR__ "32"
#elif __BITS__ == 64
	#define __BIT_STR__ "64"
#elif __BITS__ == 8
	#define __BIT_STR__ "8"
#endif

//: general headers for devkit
// #include "alice.h"
#include "call.h" // part of attributes of others' compilers
#include "flag.h" // may be used for Operating System Development

#endif
