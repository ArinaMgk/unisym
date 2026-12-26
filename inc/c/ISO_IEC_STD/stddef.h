#include "../stdinc.h"

// ---- macro ---- //

#ifndef NULL
	#if defined(_INC_CPP) || defined(__cplusplus)
	#define NULL 0
	#else
	#define NULL ((void*)0)
	#endif
#endif

// ---- keyfn ---- //
#ifndef offsetof
	#if defined(__GNUC__) || defined(__clang__)
	#define offsetof(s,m) __builtin_offsetof(s, m)
	#else
	#define offsetof(s,m) ((size_t)&(((s*)0)->m))
	#endif
#endif

