#ifndef NATIVE_GUEST_COPY_H
#define NATIVE_GUEST_COPY_H

/* Linux-only checked copies, NOT a map/borrow API. The address of a guest
 * byte is base + its uint32_t guest address. Callers must choose the correct
 * arena/identity base and supply any higher-level ownership bounds. In identity
 * mode, mapped host runtime memory is also addressable: these calls are not a
 * guest sandbox or an allocation-ownership check. No guest
 * range may wrap 2^32 and no host address range may wrap uintptr_t. At most
 * 1 MiB is copied per call; split larger operations deliberately.
 *
 * Success means all bytes were copied, not that a mapping is pinned: another
 * thread may change contents or mappings at any time. A failed/short read may
 * alter a prefix of dst. A failed/short write may already have changed a
 * prefix of guest memory; writes are NOT atomic and must not be retried or
 * rolled back under an assumption of stable mappings. Never return a raw
 * guest pointer from these operations. NGC_INVALID rejects bounds before a
 * syscall; NGC_SYSCALL reports errno and zero transferred; NGC_PARTIAL reports
 * the positive/zero short count with error=0; NGC_OK means the full count.
 * Zero length succeeds without probing memory after address bounds checks.
 * If a mapping is replaced, even a successful copy can target the replacement.
 * Copies are not snapshots of concurrently modified data. Local/guest buffers
 * should not overlap. Local buffers must remain valid and synchronized. Calls
 * are length-bounded, not time-bounded; page faults can block. Kernel support,
 * seccomp, or policy may return syscall errors, or a filter may kill the process.
 * There is no unsafe fallback. */
#include <errno.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/uio.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

/* glibc exposes syscall only with feature macros that might be too late when
 * this header is included; this is its standard Linux libc declaration. */
#ifndef _WIN32
#ifdef __cplusplus
extern "C" {
#endif
extern long int syscall(long int, ...);
#ifdef __cplusplus
}
#endif
#endif

#define NGC_MAX_COPY ((size_t)1048576)
enum { NGC_OK = 0, NGC_INVALID = 1, NGC_SYSCALL = 2, NGC_PARTIAL = 3 };
typedef struct { int status; size_t transferred; int error; } ngc_result;

static inline ngc_result ngc_copy(uintptr_t base, uint32_t guest, void *buffer, size_t len, int write)
{
    ngc_result r = { NGC_OK, 0, 0 };
#ifndef _WIN32
    struct iovec local, remote;
#endif
    uintptr_t addr;
    long n;
    if (len > NGC_MAX_COPY || (uint64_t)len > UINT64_C(0x100000000) - guest ||
        base > UINTPTR_MAX - (uintptr_t)guest) {
        r.status = NGC_INVALID; return r;
    }
    addr = base + (uintptr_t)guest;
    if (len && (addr > UINTPTR_MAX - (len - 1) ||
                (uintptr_t)buffer > UINTPTR_MAX - (len - 1))) {
        r.status = NGC_INVALID; return r;
    }
    if (!len) return r;
#ifdef _WIN32
#ifdef MAD2_UWP
    /* UWP forbids ReadProcessMemory/WriteProcessMemory.  Check each committed page
     * with VirtualQuery (allowed) and copy directly; a bad page fails like a short
     * read instead of faulting. */
    {
        size_t done = 0; int bad = 0;
        while (done < len) {
            MEMORY_BASIC_INFORMATION m;
            void *p = (void *)(addr + done);
            size_t chunk = len - done;
            if (!VirtualQuery((LPCVOID)p, &m, sizeof m) || m.State != MEM_COMMIT ||
                (m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) ||
                (write && !(m.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)))) { bad = 1; break; }
            size_t avail = (size_t)((char *)m.BaseAddress + m.RegionSize - (char *)p);
            if (avail < chunk) chunk = avail;
            if (write) memcpy((char *)p, (const char *)buffer + done, chunk);
            else memcpy((char *)buffer + done, (const char *)p, chunk);
            done += chunk;
        }
        if (bad) { if (done) n = (long)done; else { errno = EFAULT; n = -1; } }
        else n = (long)len;
    }
#else
    /* ReadProcessMemory/WriteProcessMemory on ourselves: an unmapped range fails (or copies a prefix) instead of faulting. */
    {
        SIZE_T got = 0;
        BOOL ok = write ? WriteProcessMemory(GetCurrentProcess(), (LPVOID)addr, buffer, len, &got)
                        : ReadProcessMemory(GetCurrentProcess(), (LPCVOID)addr, buffer, len, &got);
        n = (!ok && !got) ? -1 : (long)got;
        if (n < 0) errno = EFAULT;
    }
#endif
#else
    local.iov_base = buffer; local.iov_len = len;
    remote.iov_base = (void *)addr; remote.iov_len = len;
    static pid_t ngc_pid;
    if (!ngc_pid) ngc_pid = getpid();
    n = syscall(write ? SYS_process_vm_writev : SYS_process_vm_readv,
                ngc_pid, &local, 1UL, &remote, 1UL, 0UL);
#endif
    if (n < 0) { r.status = NGC_SYSCALL; r.error = errno; }
    else { r.transferred = (size_t)n; if ((size_t)n != len) r.status = NGC_PARTIAL; }
    return r;
}
static inline ngc_result ngc_read(uintptr_t base, uint32_t guest, void *dst, size_t len)
{ return ngc_copy(base, guest, dst, len, 0); }
static inline ngc_result ngc_write(uintptr_t base, uint32_t guest, const void *src, size_t len)
{ return ngc_copy(base, guest, (void *)src, len, 1); }
#endif
