// compat.c - glibc functions newer than the build's glibc 2.28 that the loader's bionic hooks call:
// the system's own when it has them (ArkOS: glibc 2.30), else an equivalent.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <time.h>

int pthread_cond_clockwait(pthread_cond_t *c, pthread_mutex_t *m, clockid_t clk, const struct timespec *abs)
{
    static int (*real)(pthread_cond_t *, pthread_mutex_t *, clockid_t, const struct timespec *);
    static int looked;
    if (!looked) { real = dlsym(RTLD_NEXT, "pthread_cond_clockwait"); looked = 1; }
    if (real) return real(c, m, clk, abs);
    if (clk == CLOCK_REALTIME) return pthread_cond_timedwait(c, m, abs);
    struct timespec now, rt;
    clock_gettime(clk, &now);
    clock_gettime(CLOCK_REALTIME, &rt);
    long long ns = (abs->tv_sec - now.tv_sec) * 1000000000LL + (abs->tv_nsec - now.tv_nsec);
    if (ns < 0) ns = 0;
    ns += rt.tv_nsec;
    rt.tv_sec += ns / 1000000000LL; rt.tv_nsec = ns % 1000000000LL;
    return pthread_cond_timedwait(c, m, &rt);
}
