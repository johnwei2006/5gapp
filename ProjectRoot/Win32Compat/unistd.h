#ifndef WIN32_COMPAT_UNISTD_H
#define WIN32_COMPAT_UNISTD_H

#ifdef __WIN__

#include <io.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <process.h>
#include <direct.h>
#include <BaseTsd.h>
#include <string.h>

typedef SSIZE_T ssize_t;

#define F_OK 0
#define R_OK 4
#define W_OK 2
#define close _close
#define unlink _unlink
#define fdopen _fdopen
#define fsync(fd) (_commit(fd) == 0 ? 0 : -1)

static __inline int win32_mkstemp(char *tpl)
{
    size_t length = strlen(tpl);
    if (length < 6 || strcmp(tpl + length - 6, "XXXXXX") != 0) {
        return -1;
    }
    if (_mktemp_s(tpl, length + 1) != 0) {
        return -1;
    }
    return _open(tpl, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY, _S_IREAD | _S_IWRITE);
}

#define mkstemp win32_mkstemp

#endif /* __WIN__ */
#endif /* WIN32_COMPAT_UNISTD_H */
