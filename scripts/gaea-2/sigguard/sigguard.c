/*
 * sigguard - preserve Wine's alternate signal stack when ROCm's libLLVM
 * installs its own stack on a thread that is running HIP work.
 *
 * Wine stores per-thread Unix state inside a 64 KiB aligned allocation and
 * locates it in signal handlers by masking RSP. ROCm's libLLVM calls
 * sigaltstack() on HIP worker threads and replaces Wine's alternate stack.
 * A later SIGUSR1 suspension lands on the LLVM stack, where Wine computes a
 * bogus thread_data pointer and takes the no-TEB path in usr1_handler(). That
 * path enters a context-less server select, so CoreCLR waits forever for a
 * suspended thread context that is never sent.
 *
 * This preload wrapper forwards all calls to the real sigaltstack() except
 * updates requested by libLLVM while Wine already has an alternate stack
 * installed. In that case the existing stack is left in place and reported
 * back through the optional old_stack output argument.
 *
 * Diagnose with SIGGUARD_LOG=/path/to/log.
 */

#define _GNU_SOURCE

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>

static int (*real_sigaltstack)(const stack_t *, stack_t *);
static __thread int in_hook;

/**
 * Append a formatted diagnostic line to the path in SIGGUARD_LOG.
 *
 * @param fmt printf-style format string.
 * @return Nothing.
 */
static void sigguard_log(const char *fmt, ...)
{
    const char *path = getenv("SIGGUARD_LOG");
    char buffer[768];
    va_list args;
    int length;
    int fd;

    if (!path || !*path) return;

    va_start(args, fmt);
    length = vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    if (length <= 0) return;

    fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;

    if (length > (int)sizeof(buffer)) length = (int)sizeof(buffer);
    (void)write(fd, buffer, (size_t)length);
    close(fd);
}

/**
 * Resolve the shared object containing a return address.
 *
 * @param address Return address inside the caller.
 * @return Shared object path, or an empty string when unavailable.
 */
static const char *sigguard_caller_path(void *address)
{
    Dl_info info;

    if (dladdr(address, &info) && info.dli_fname) return info.dli_fname;
    return "";
}

/**
 * Intercept sigaltstack calls and keep Wine's signal stack for LLVM callers.
 *
 * @param ss Requested alternate signal stack, or NULL to query.
 * @param old Optional output receiving the previous alternate signal stack.
 * @return Zero on success, or -1 with errno set on failure.
 */
int sigaltstack(const stack_t *ss, stack_t *old)
{
    stack_t current;
    void *caller_address;
    const char *caller;
    int saved_errno;
    int result;
    int call_errno;
    int ignore;

    if (!real_sigaltstack) {
        real_sigaltstack = dlsym(RTLD_NEXT, "sigaltstack");
        if (!real_sigaltstack) {
            errno = ENOSYS;
            return -1;
        }
    }

    if (in_hook) return real_sigaltstack(ss, old);

    in_hook = 1;
    saved_errno = errno;
    caller_address = __builtin_return_address(0);
    caller = sigguard_caller_path(caller_address);
    ignore = 0;

    if (ss && strstr(caller, "libLLVM.so")) {
        if (real_sigaltstack(NULL, &current) == 0 &&
            current.ss_sp != NULL &&
            !(current.ss_flags & SS_DISABLE)) {
            ignore = 1;
            if (old) *old = current;
            sigguard_log(
                "tid=%ld action=preserve_wine_stack caller=%s requested=%p "
                "requested_size=%zu preserved=%p preserved_size=%zu\n",
                (long)syscall(SYS_gettid), caller, ss->ss_sp, ss->ss_size,
                current.ss_sp, current.ss_size);
        }
    }

    if (ignore) {
        errno = saved_errno;
        in_hook = 0;
        return 0;
    }

    result = real_sigaltstack(ss, old);
    call_errno = errno;

    if (result == 0 && ss) {
        sigguard_log(
            "tid=%ld action=forward caller=%s stack=%p size=%zu flags=%d\n",
            (long)syscall(SYS_gettid), caller, ss->ss_sp, ss->ss_size,
            ss->ss_flags);
    }

    errno = call_errno;
    in_hook = 0;
    return result;
}
