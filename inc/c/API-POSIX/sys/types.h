// Reuse toolchain types outside Mecocoa; do not mix hosted and target ABI definitions.
#if !defined(_ACCM) && !defined(_MCCA) && defined(_MSC_VER)
#	ifndef _INC_POSIX_SYS_TYPES_NATIVE
#		define _INC_POSIX_SYS_TYPES_NATIVE
#		include <sys/types.h>
#	endif
#elif !defined(_ACCM) && !defined(_MCCA) && defined(__has_include_next)
#	if __has_include_next(<sys/types.h>)
#		include_next <sys/types.h>
#		define _INC_POSIX_SYS_TYPES_NATIVE
#	endif
#elif !defined(_ACCM) && !defined(_MCCA) && (defined(__GNUC__) || defined(__clang__))
#	include_next <sys/types.h>
#	define _INC_POSIX_SYS_TYPES_NATIVE
#endif

#ifndef _INC_POSIX_SYS_TYPES_NATIVE
#ifndef _INC_POSIX_SYS_TYPES_H
#define _INC_POSIX_SYS_TYPES_H

#include "../../stdinc.h"
#include "../api_posix.h"
#include "../../ISO_IEC_STD/time.h"

// POSIX.1 sys/types.h: https://pubs.opengroup.org/onlinepubs/9799919799/basedefs/sys_types.h.html.
typedef uint64 dev_t;
typedef uint64 ino_t;
typedef uint64 nlink_t;
typedef uint32 mode_t;
typedef stdsint blksize_t;
typedef sint64 blkcnt_t;
typedef uint64 fsblkcnt_t;
typedef uint64 fsfilcnt_t;
typedef stdsint ssize_t;
typedef stdsint suseconds_t;
typedef int clockid_t;
typedef void* timer_t;
typedef stdsint key_t;

#endif

#endif
