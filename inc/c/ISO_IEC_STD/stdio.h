// UTF-8
#include "../stdinc.h"
#include "../consio.h"

// ---- TYPE
// size_t よ system/
//{} FILE
//{} fpos_t
#if defined(_ACCM) || defined(_MCCA)
typedef struct __mcca_FILE FILE;
typedef sint64 fpos_t;
#endif

// ---- MACRO
//   NULL よ archit.h
//{} _IOFBF
//{} _IOLBF
//{} _IONBF
//{} BUFSIZ
//{} EOF
//{} FOPEN_MAX
//{} FILENAME_MAX
//{} L_tmpnam
//{} SEEK_CUR
//{} SEEK_END
//{} SEEK_SET
//{} TMP_MAX
#if defined(_ACCM) || defined(_MCCA)
#ifndef BUFSIZ
#define BUFSIZ 1024
#endif
#ifndef EOF
#define EOF (-1)
#endif
#ifndef SEEK_CUR
#define SEEK_CUR 1
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#endif
//よ _STD_SRC_t
//   stderr
//   stdin
//   stdout

// ---- FUNCTION

// ---- { Operations on files } ----
//{} int remove(const char* filename);
_ESYM_C int rename(const char* oldpath, const char* newpath);
_ESYM_C int renameat(int source_fd, const char* source, int destination_fd, const char* destination);
//{} FILE* tmpfile(void);
//{} char* tmpnam(char* s);

// ---- { File access } ----
//{} int fclose(FILE* stream);
//{} int fflush(FILE* stream);
//{} FILE* fopen(const char* restrict filename, const char* restrict mode);
//{} FILE* freopen(const char* restrict filename, const char* restrict mode, FILE* restrict //{} stream);
//{} void setbuf(FILE* restrict stream, char* restrict buf);
//{} int setvbuf(FILE* restrict stream, char* restrict buf, int mode, size_t size);

// ---- { Formatted input/output } ----
//{} int fprintf(FILE restrict stream, const char restrict format, ...);
//{} int fscanf(FILE restrict stream, const char restrict format, ...);

_ESYM_C
int printf(const char* /*restrict*/ format, ...);
// #define printf outsfmt

//{} int scanf(const char* restrict format, ...);

// int sprintf(char* restrict s, const char* restrict format, ...);
#define sprintf outsfmtbuf


//{} int sscanf(const char* restrict s, const char* restrict format, ...);
//{} int vfprintf(FILE* restrict stream, const char* restrict format, va_list arg);
//{} int vfscanf(FILE* restrict stream, const char* restrict format, va_list arg);

// int vprintf(const char* restrict format, va_list arg);
#define vprintf outsfmtlst

//{} int vscanf(const char* restrict format, va_list arg);


// int snprintf(char* restrict s, size_t n, const char* restrict format, ...);
#define snprintf outsfmtbufn

// int vsnprintf(char* restrict s, size_t n, const char* restrict format, va_list arg);
#define vsnprintf outsfmtlstbufn

// int vsprintf(char* restrict s, const char* restrict format, va_list arg);
#define vsprintf outsfmtlstbuf

//{} int vsscanf(const char* restrict s, const char* restrict format, va_list arg);

// ---- { Character input/output } ----
//{} int fgetc(FILE* stream);
//{} char* fgets(char* restrict s, int n, FILE* restrict stream);
//{} int fputc(int c, FILE* stream);
//{} int fputs(const char* restrict s, FILE* restrict stream);
//{} int getc(FILE* stream);
//{} int getchar(void);
//{} char* gets(char* s);
//{} int putc(int c, FILE* stream);

// int putchar(int c);
#define putchar outc

_ESYM_C
int puts(const char* s);
//OUTDATED: #define puts outs

//{} int ungetc(int c, FILE* stream);

// ---- { Direct input/output } ----
//{} size_t fread(void* restrict ptr, size_t size, size_t nmemb, FILE* restrict stream);
//{} size_t fwrite(const void* restrict ptr, size_t size, size_t nmemb, FILE* restrict stream);

// ---- { File positioning } ----
//{} int fgetpos(FILE* restrict stream, fpos_t* restrict pos);
//{} int fseek(FILE* stream, long offset, int whence);
//{} int fsetpos(FILE* stream, const fpos_t* pos);
//{} long int ftell(FILE* stream);
//{} void rewind(FILE* stream);

#if defined(_ACCM) || defined(_MCCA)
#ifdef __cplusplus
extern "C" {
#endif
	extern FILE* stderr;
	extern FILE* stdin;
	extern FILE* stdout;

int fclose(FILE* stream);
int fflush(FILE* stream);
FILE* fopen(const char* filename, const char* mode);
int fprintf(FILE* stream, const char* format, ...);
int fgetc(FILE* stream);
char* fgets(char* s, int n, FILE* stream);
int fputc(int c, FILE* stream);
int fputs(const char* s, FILE* stream);
size_t fread(void* ptr, size_t size, size_t nmemb, FILE* stream);
size_t fwrite(const void* ptr, size_t size, size_t nmemb, FILE* stream);
int fgetpos(FILE* stream, fpos_t* pos);
int fseek(FILE* stream, long offset, int whence);
int fsetpos(FILE* stream, const fpos_t* pos);
long int ftell(FILE* stream);
int vfprintf(FILE* stream, const char* format, para_list arg);
void rewind(FILE* stream);
#ifdef __cplusplus
}
#endif
#endif

// ---- { Error-handling } ----
//{} void clearerr(FILE* stream);
//{} int feof(FILE* stream);
//{} int ferror(FILE* stream);
//{} void perror(const char* s);

