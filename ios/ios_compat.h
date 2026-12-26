#pragma once
// iOS does not support launching arbitrary child processes or allocating PTYs.
// Return explicit ENOTSUP instead of relying on unavailable desktop APIs.
#include <TargetConditionals.h>
#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#if TARGET_OS_IOS
static inline int leno_ios_unsupported(void) { errno = ENOTSUP; return -1; }
static inline FILE *leno_ios_popen(const char *c, const char *m) {
    (void)c; (void)m; errno = ENOTSUP; return NULL;
}
#define fork() ((pid_t)leno_ios_unsupported())
#define system(...) leno_ios_unsupported()
#define execl(...) leno_ios_unsupported()
#define execv(...) leno_ios_unsupported()
#define execvp(...) leno_ios_unsupported()
#define posix_openpt(...) leno_ios_unsupported()
#define grantpt(...) leno_ios_unsupported()
#define unlockpt(...) leno_ios_unsupported()
#define ptsname(...) ((char *)(errno = ENOTSUP, NULL))
#define popen(...) leno_ios_popen(__VA_ARGS__)
#define pclose(...) leno_ios_unsupported()
#endif
