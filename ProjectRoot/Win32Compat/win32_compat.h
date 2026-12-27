#ifndef WIN32_COMPAT_H
#define WIN32_COMPAT_H

#ifdef __WIN__

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef _WINSOCK_DEPRECATED_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#endif
#ifndef _CRT_RAND_S
#define _CRT_RAND_S
#endif
#ifndef HAVE_STRUCT_TIMESPEC
#define HAVE_STRUCT_TIMESPEC
#endif

#include <time.h>
#include <sys/stat.h>

#ifndef __thread
#define __thread __declspec(thread)
#endif

#ifndef S_ISREG
#define S_ISREG(mode) (((mode) & _S_IFMT) == _S_IFREG)
#endif

static __inline struct tm *localtime_r(const time_t *timer, struct tm *result)
{
    return localtime_s(result, timer) == 0 ? result : NULL;
}

#endif /* __WIN__ */
#endif /* WIN32_COMPAT_H */
