// ASCII C99 TAB4 CRLF
// LastCheck: 20240428
// AllAuthor: @dosconio
// ModuTitle: General Header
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
// FOR Win64 on x86_64 ONLY

#ifndef _INC_ARCHITECT_i8051
#define _INC_ARCHITECT_i8051

// ---- ---- ISO/IEC stdint.h ---- ----

#ifndef _INC_STDINTS_DEFINED

// int measures 2-bytes
typedef signed char int8_t;
typedef unsigned char   uint8_t;
typedef short  int16_t;
typedef unsigned short  uint16_t;
typedef long  int32_t;
typedef unsigned long  uint32_t;

typedef signed char int_least8_t;
typedef signed char int_fast8_t;
typedef unsigned char   uint_least8_t;
typedef unsigned char uint_fast8_t;

typedef short  int_least16_t;
typedef int  int_fast16_t;
typedef unsigned short  uint_least16_t;
typedef int  uint_fast16_t;

typedef   signed long   int_least32_t;
typedef   signed long   int_fast32_t;
typedef unsigned long  uint_least32_t;
typedef unsigned long  uint_fast32_t;

typedef long  intmax_t;
typedef unsigned long   uintmax_t;

#endif


#ifndef SIZE_MAX
#define SIZE_MAX UINT32_MAX
#define PTRDIFF_MIN INT32_MIN
#define PTRDIFF_MAX INT32_MAX
#endif

// limits.h

#define INT_MIN     INT16_MIN
#define INT_MAX     INT16_MAX
#define UINT_MAX    UINT16_MAX

#define LONG_MIN    INT32_MIN
#define LONG_MAX    INT32_MAX
#define ULONG_MAX   UINT32_MAX

#undef LLONG_MAX 
#undef LLONG_MIN 
#undef ULLONG_MAX

// stddef.h
#if !defined(_INC_STDSIZE_DEFINED)
typedef long signed int ptrdiff_t;
typedef long unsigned int size_t;
//{TODO} typedef long unsigned int wchar_t;//{TEMP}
#endif
#endif // !_HOST_WIN64_
