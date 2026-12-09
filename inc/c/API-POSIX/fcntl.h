
#include "../stdinc.h"
#ifndef _INC_API_POSIX_FCNTL
#define _INC_API_POSIX_FCNTL

#include "sys/types.h"

#if defined(_INC_CPP) || defined(__cplusplus)
extern "C" {
#endif

	#define AT_FDCWD (-100)
	#define AT_SYMLINK_NOFOLLOW 0x100
	#define AT_EACCESS 0x200
	#define AT_REMOVEDIR 0x200

	// POSIX.1-2008 standard flags
	#define O_RDONLY    0
	#define O_WRONLY    1
	#define O_RDWR      2
	#define O_ACCMODE   3

	#define O_CREAT     0x40
	#define O_EXCL      0x80
	#define O_NOCTTY    0x100
	#define O_TRUNC     0x200
	#define O_APPEND    0x400
	#define O_NONBLOCK  0x800
	#define O_DIRECTORY 0x10000

	#define F_GETFL     3
	#define F_SETFL     4

	/// @brief  open file
	/// @param  path: file path
	/// @param  oflag: access mode and flags
	/// @param  ...: optional mode (if O_CREAT)
	/// @return file descriptor, -1 if error
	int open(const char* path, int oflag, ...);
	int openat(int directory_fd, const char* path, int oflag, ...);
	int fcntl(int fd, int cmd, ...);

#if defined(_INC_CPP) || defined(__cplusplus)
}
#endif
#endif
