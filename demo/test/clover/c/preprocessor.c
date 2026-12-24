// ASCII C99 TAB4 LF
// Docutitle: Clover C Preprocessor Test
// Codifiers: @ArinaMgk
// Copyright: UNISYM, under Apache License 2.0

#define BASE 3
#define NEXT BASE + 1
#define ADD(left, right) ((left) + (right))
#define TWICE(value) ADD(value, value)
#define MAKE_NAME(left, right) left ## right
#define STRINGIFY(value) #value
#define FIRST(first, ...) first
#define REDIRECT TARGET
#define TARGET(value) value
#define STDINC_HEADER "../../../../inc/c/stdinc.h"

#if !defined(__has_include) || !__has_include(STDINC_HEADER)
missing_header_query_support
#elif __has_include("clover-missing-header.h") || __has_include(<clover-missing-header.h>)
unexpected_header_query_result
#elif !__has_include("preprocessor.c")
missing_source_relative_header_query
#endif

#include STDINC_HEADER
#include "../../../../inc/c/stdinc.h"

#if __STDC_VERSION__ == 201112L
	#define STANDARD_VERSION_CHECK 1
#else
	#define STANDARD_VERSION_CHECK 0
#endif

#if defined(BASE) && defined NEXT && NEXT == 4
	#define SELECTED 10
#elif BASE == 2
	#define SELECTED 20
#else
	#define SELECTED 30
#endif

#if sizeof(char) == 1 && sizeof(short int) == 2 && sizeof(int) == 4 && \
	 sizeof(long) == 8 && sizeof(unsigned long long) == 8 && \
	 sizeof(_Bool) == 1 && sizeof(float) == 4 && sizeof(double) == 8 && \
	 sizeof(const int*) == 8 && sizeof(void*) == 8
	#define TARGET_SIZE_CHECK 1
#else
	#define TARGET_SIZE_CHECK 0
#endif

#undef BASE

#ifndef BASE
	#define EXTRA 2
#else
	#define EXTRA 100
#endif

#if 0 && (1 / 0)
	invalid tokens in an inactive branch
#endif

int main(void) {
	int MAKE_NAME(local, _value) = TWICE(2);
	return SELECTED + EXTRA + local_value +
		FIRST(3, 100) + REDIRECT(5) + STRINGIFY(ok)[0] - 'o' + _BYTE_BITS_ +
		TARGET_SIZE_CHECK + STANDARD_VERSION_CHECK;
}
