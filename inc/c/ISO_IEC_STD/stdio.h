// UTF-8
#include "../stdinc.h"
#include "../consio.h"

// ---- TYPE
// size_t よ system/
// FILE
#if defined(_ACCM) || defined(_MCCA)
typedef struct __mcca_FILE FILE;
#else
struct FILE;
typedef struct FILE FILE;
#endif
typedef sint64 fpos_t;

// ---- MACRO
//   NULL よ archit.h
//{} _IOFBF
//{} _IOLBF
//{} _IONBF

#ifndef BUFSIZ
#define BUFSIZ 1024
#endif

#ifndef EOF
#define EOF (-1)
#endif

//{} FOPEN_MAX
//{} FILENAME_MAX
//{} L_tmpnam

#ifndef SEEK_CUR
#define SEEK_CUR 1
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif
#ifndef SEEK_SET
#define SEEK_SET 0
#endif

//{} TMP_MAX

//よ _STD_SRC_t
_ESYM_C FILE* stderr;
_ESYM_C FILE* stdin;
_ESYM_C FILE* stdout;

// ---- FUNCTION

// ---- { Operations on files } ----
//{} int remove(const char* filename);
_ESYM_C int rename(const char* oldpath, const char* newpath);
_ESYM_C int renameat(int source_fd, const char* source, int destination_fd, const char* destination);
//{} FILE* tmpfile(void);
//{} char* tmpnam(char* s);

// ---- { File access } ----
_ESYM_C int fclose(FILE* stream);
_ESYM_C int fflush(FILE* stream);
_ESYM_C FILE* fopen(const char* /*restrict*/ filename, const char* /*restrict*/ mode);
//{} FILE* freopen(const char* restrict filename, const char* restrict mode, FILE* restrict //{} stream);
//{} void setbuf(FILE* restrict stream, char* restrict buf);
//{} int setvbuf(FILE* restrict stream, char* restrict buf, int mode, size_t size);

// ---- { Formatted input/output } ----
_ESYM_C int fprintf(FILE* /*restrict*/ stream, const char* /*restrict*/ format, ...);
//{} int fscanf(FILE* /*restrict*/ stream, const char* /*restrict*/ format, ...);

_ESYM_C
int printf(const char* /*restrict*/ format, ...);
// #define printf outsfmt

//{} int scanf(const char* restrict format, ...);

// int sprintf(char* restrict s, const char* restrict format, ...);
#define sprintf outsfmtbuf


//{} int sscanf(const char* restrict s, const char* restrict format, ...);
_ESYM_C int vfprintf(FILE* /*restrict*/ stream, const char* /*restrict*/ format, va_list arg);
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
_ESYM_C int fgetc(FILE* stream);
_ESYM_C char* fgets(char* /*restrict*/ s, int n, FILE* /*restrict*/ stream);
_ESYM_C int fputc(int c, FILE* stream);
_ESYM_C int fputs(const char* /*restrict*/ s, FILE* /*restrict*/ stream);
_ESYM_C int getc(FILE* stream);
_ESYM_C int getchar(void);
_ESYM_C char* gets(char* s);
_ESYM_C int putc(int c, FILE* stream);

// int putchar(int c);
#define putchar outc

_ESYM_C
int puts(const char* s);
//OUTDATED: #define puts outs

//{} int ungetc(int c, FILE* stream);

// ---- { Direct input/output } ----
_ESYM_C size_t fread(void* /*restrict*/ ptr, size_t size, size_t nmemb, FILE* /*restrict*/ stream);
_ESYM_C size_t fwrite(const void* /*restrict*/ ptr, size_t size, size_t nmemb, FILE* /*restrict*/ stream);

// ---- { File positioning } ----
_ESYM_C int fgetpos(FILE* /*restrict*/ stream, fpos_t* /*restrict*/ pos);
_ESYM_C int fseek(FILE* stream, long offset, int whence);
_ESYM_C int fsetpos(FILE* stream, const fpos_t* pos);
_ESYM_C long int ftell(FILE* stream);
_ESYM_C void rewind(FILE* stream);

// ---- { Error-handling } ----
//{} void clearerr(FILE* stream);
//{} int feof(FILE* stream);
//{} int ferror(FILE* stream);
//{} void perror(const char* s);

