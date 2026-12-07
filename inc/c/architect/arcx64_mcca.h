// ASCII C99 TAB4 CRLF
// LastCheck: 2026JUN19
// AllAuthor: @dosconio
// ModuTitle: Architecture-specific definitions for Mecocoa x64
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
// FOR Mecocoa x64 on x86_64 ONLY
// DO NOT INC THIS - ONLY FOR INNER MECHANISM, which is true for parallels.

#ifndef _INC_ARCHITECT_MCCA_X64_
#define _INC_ARCHITECT_MCCA_X64_

#ifndef _INC_DEPEND_STDINT
// ---- ---- ISO/IEC stdint.h ---- ----

#ifndef _INC_STDINTS_DEFINED
	typedef signed char int8_t;
	typedef unsigned char uint8_t;
	typedef short int16_t;
	typedef unsigned short uint16_t;
	typedef int int32_t;
	typedef unsigned uint32_t;
	typedef long long int64_t;
	typedef unsigned long long uint64_t;
#endif
#endif

#ifndef _INC_DEPEND_LIMITS
// limits.h

	#ifndef INT_MIN
		#define INT_MIN INT32_MIN
	#endif
	#ifndef INT_MAX
		#define INT_MAX INT32_MAX
	#endif
	#ifndef UINT_MAX
		#define UINT_MAX UINT32_MAX
	#endif

	#ifndef LONG_MIN
		#define LONG_MIN (-__LONG_MAX__ - 1L)
	#endif
	#ifndef LONG_MAX
		#define LONG_MAX __LONG_MAX__
	#endif
	#ifndef ULONG_MAX
		#define ULONG_MAX (2UL * __LONG_MAX__ + 1UL)
	#endif

	#ifndef LLONG_MAX
		#define LLONG_MAX INT64_MAX
	#endif
	#ifndef LLONG_MIN
		#define LLONG_MIN INT64_MIN
	#endif
	#ifndef ULLONG_MAX
		#define ULLONG_MAX UINT64_MAX
	#endif
#endif

#ifndef _INC_DEPEND_STDDEF
// stddef.h
	#ifndef SIZE_MAX
		#define SIZE_MAX UINT64_MAX
		#define PTRDIFF_MIN INT64_MIN
		#define PTRDIFF_MAX INT64_MAX
	#endif
	#if !defined(_INC_STDSIZE_DEFINED)
		typedef uint64_t size_t;
		typedef int64_t ptrdiff_t;
	#endif
#endif

#endif
