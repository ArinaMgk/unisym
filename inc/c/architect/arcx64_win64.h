// ASCII C99 TAB4 CRLF
// LastCheck: RFZ23
// AllAuthor: @dosconio
// ModuTitle: Architecture-specific definitions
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
// DO NOT INC THIS - ONLY FOR INNER MECHANISM, which is true for parallels.

#ifndef _INC_ARCHITECT_WIN64_
#define _INC_ARCHITECT_WIN64_

// ---- ---- ISO/IEC stdint.h ---- ----
#ifndef _INC_STDINTS_DEFINED
	typedef signed char int8_t;
	typedef unsigned char   uint8_t;
	typedef short  int16_t;
	typedef unsigned short  uint16_t;
	typedef int  int32_t;
	typedef unsigned   uint32_t;
	typedef long long  int64_t;
	typedef unsigned long long   uint64_t;

	typedef signed char int_least8_t;
	typedef signed char int_fast8_t;
	typedef unsigned char   uint_least8_t;
	typedef unsigned char uint_fast8_t;

	typedef short  int_least16_t;
	#if defined(__GNUC__)
		typedef short  int_fast16_t;
	#else
		typedef int    int_fast16_t;
	#endif
	typedef unsigned short  uint_least16_t;
	#if defined(__GNUC__)
		typedef unsigned short  uint_fast16_t;
	#else
		typedef unsigned  uint_fast16_t;
	#endif
	
	typedef int  int_least32_t;
	typedef int  int_fast32_t;
	typedef unsigned   uint_least32_t;
	typedef unsigned   uint_fast32_t;

	typedef long long  int_least64_t;
	typedef long long  int_fast64_t;
	typedef unsigned long long   uint_least64_t;
	typedef unsigned long long   uint_fast64_t;

	typedef long long  intmax_t;
	typedef unsigned long long   uintmax_t;
#endif


	#ifndef SIZE_MAX
		#define SIZE_MAX UINT64_MAX
		#define PTRDIFF_MIN INT64_MIN
		#define PTRDIFF_MAX INT64_MAX
	#endif

// limits.h
#ifndef INT_MIN
	#define INT_MIN     INT32_MIN
	#define INT_MAX     INT32_MAX
	#define UINT_MAX    UINT32_MAX

	#define LONG_MIN    INT_MIN 
	#define LONG_MAX    INT_MAX 
	#define ULONG_MAX   UINT_MAX

	#define LLONG_MIN   INT64_MIN
	#define LLONG_MAX   INT64_MAX
	#define ULLONG_MAX  UINT64_MAX
#endif
	
// stddef.h
	#if !defined(_INC_STDSIZE_DEFINED)
	typedef int64_t ptrdiff_t;
	typedef uint64_t size_t;
	#endif
	//{TODO} typedef unsigned long wchar_t;//{TEMP}

#endif // !_HOST_WIN64_
