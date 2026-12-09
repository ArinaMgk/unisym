
#include "../stdinc.h"
#ifndef _INC_API_POSIX_UNISTD
#define _INC_API_POSIX_UNISTD

#include "sys/types.h"

#if defined(_INC_CPP) || defined(__cplusplus)
extern "C" {
#endif

// ---- TASKMAN

	/// @brief  exit self
	/// @param status: exit status
	[[noreturn]] void _exit(int status);


	/// @brief  clone self
	/// @return parent: return unzero pid of child if successful, -1 if error; child: return zero
	pid_t fork(void);

	/// @brief  get process id
	/// @return: process id
	pid_t getpid(void);

	// POSIX.1 <unistd.h> process identity interfaces.
	uid_t getuid(void);
	uid_t geteuid(void);
	gid_t getgid(void);
	gid_t getegid(void);
	int setuid(uid_t uid);
	int setgid(gid_t gid);
	int seteuid(uid_t uid);
	int setegid(gid_t gid);
	int getgroups(int size, gid_t list[]);
	int chown(const char* path, uid_t owner, gid_t group);
	int fchown(int fd, uid_t owner, gid_t group);

	/// @brief  execute a file
	/// @param  path: path to the executable
	/// @param  argv: argument vector
	/// @param  envp: environment vector
	/// @return -1 if error
	int execve(const char* path, char* const argv[], char* const envp[]);

	/// @brief  execute a file
	/// @param  path: path to the executable
	/// @param  argv: argument vector
	/// @return -1 if error
	int execv(const char* path, char* const argv[]);


// ---- FILEMAN

	// POSIX.1 file access and size operations.
	#define F_OK 0
	#define R_OK 4
	#define W_OK 2
	#define X_OK 1
	int truncate(const char* path, off_t length);
	int ftruncate(int fd, off_t length);
	int access(const char* path, int mode);
	int faccessat(int directory_fd, const char* path, int mode, int flags);
	int unlinkat(int directory_fd, const char* path, int flags);
	// open in fcntl.h

	/// @brief  change current working directory
	/// @param  path: target directory path
	/// @return 0 if successful, -1 if error
	int chdir(const char* path);

	/// @brief  get current working directory
	/// @param  buf: destination buffer
	/// @param  size: size of the buffer
	/// @return pointer to buf if successful, NULL if error
	char* getcwd(char* buf, size_t size);

	/// @brief  duplicate a file descriptor
	/// @param  oldfd: original file descriptor
	/// @param  newfd: target file descriptor to force overwrite
	/// @return newfd if successful, -1 if error
	int dup2(int oldfd, int newfd);

	/// @brief  duplicate a file descriptor
	/// @param  oldfd: original file descriptor
	/// @return new file descriptor if successful, -1 if error
	int dup(int oldfd);

	/// @brief  create an unidirectional data channel
	/// @param  pipefd: array to hold the read and write descriptors
	/// @return 0 if successful, -1 if error
	int pipe(int pipefd[2]);

	/// @brief  close file
	/// @param fd: file descriptor
	/// @return: 0 if successful, -1 if error
	int close(int fd);

	/// @brief  read from file
	/// @param fd: file descriptor
	/// @param buf: buffer
	/// @param nbyte: number of bytes to read
	/// @return: number of bytes read, -1 if error, 0 if EOF
	stdsint read(int fd, void* buf, stduint nbyte);

	/// @brief  write to file
	/// @param fd: file descriptor
	/// @param buf: buffer
	/// @param nbyte: number of bytes to write
	/// @return: number of bytes written, -1 if error
	stdsint write(int fd, const void* buf, size_t nbyte);

	/// @brief  reposition read/write file offset
	/// @param  fd: file descriptor
	/// @param  offset: file offset
	/// @param  whence: directive (SEEK_SET, SEEK_CUR, SEEK_END)
	/// @return resulting offset location from beginning, -1 if error
	off_t lseek(int fd, off_t offset, int whence);

	int link(const char* oldpath, const char* newpath);
	int symlink(const char* target, const char* linkpath);
	stdsint readlink(const char* path, char* buffer, stduint capacity);

	/// @brief  delete a name and possibly the file it refers to
	/// @param  pathname: path to the file
	/// @return 0 if successful, -1 if error
	int unlink(const char* pathname);
	int rmdir(const char* pathname);

// ----



#if defined(_INC_CPP) || defined(__cplusplus)
}
#endif
#endif
