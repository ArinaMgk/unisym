#ifndef _INC_STDARG_NEXT
#define _INC_STDARG_NEXT
#if !defined(_DEV_MGC)
#if defined(__has_include_next)
#	if __has_include_next(<stdarg.h>)
#		include_next <stdarg.h>
#	endif
#elif defined(__GNUC__) || defined(__clang__)
#include_next <stdarg.h>
#endif
#endif
#endif

#if defined(_DEV_MGC)
#ifndef _INC_MGC_STDARG
#define _INC_MGC_STDARG
#define va_list para_list
#define va_start para_ento
#define va_arg para_next
#define va_end para_endo
#endif
#else
#include "../stdinc.h" // supple

#if !defined(_STDARG_H) && !defined(__STDARG_H) && !defined(_STDARG_H_) && !defined(_ANSI_STDARG_H_) && !defined(__stdarg_h)
#define va_list para_list
#define __va_align(type) _para_align(type)
#define va_start para_ento
#define va_arg para_next
#define va_end para_endo
#define va_copy para_copy
#endif
#endif
