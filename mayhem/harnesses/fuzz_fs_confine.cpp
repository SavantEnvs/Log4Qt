// Filesystem confinement for the config harnesses (fuzz_config_common.h).
//
// A config input names files for its appenders (File=/any/path, rolling
// backups, missing parent directories), and Log4Qt creates, truncates, renames
// and removes them. Those files would outlive the input. While confinement is
// on (only inside one input), the write-side libc calls below fail with EACCES
// for any path outside the per-process scratch directory, as on a host where
// only that directory is writable; reads are untouched. The harness empties
// the scratch directory after every input. This mocks the environment (a
// sandboxed filesystem); no Log4Qt code is replaced.
//
// Built as its own translation unit, without _FILE_OFFSET_BITS, so that open()
// and open64() (and friends) can both be defined.
#undef _FILE_OFFSET_BITS
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <atomic>
#include <cerrno>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

std::atomic<bool> g_on{false};
std::string g_scratch; // canonical, no trailing '/'

std::string normalize(const std::string &abs)
{
    std::vector<std::string> parts;
    size_t i = 0;
    while (i <= abs.size())
    {
        size_t j = abs.find('/', i);
        if (j == std::string::npos)
            j = abs.size();
        std::string c = abs.substr(i, j - i);
        if (c == "..")
        {
            if (!parts.empty())
                parts.pop_back();
        }
        else if (!c.empty() && c != ".")
            parts.push_back(c);
        i = j + 1;
    }
    std::string out;
    for (const auto &p : parts)
        out += "/" + p;
    return out.empty() ? "/" : out;
}

// True if a write to `path` (relative to dirfd) stays inside the scratch dir.
// Symlink creation is refused outright, so the only symlinks under scratch are
// none: a lexical check is enough.
bool inside(int dirfd, const char *path)
{
    if (!path)
        return false;
    std::string base;
    if (path[0] != '/')
    {
        char buf[PATH_MAX];
        if (dirfd == AT_FDCWD)
        {
            if (!getcwd(buf, sizeof buf))
                return false;
        }
        else
        {
            char link[64];
            snprintf(link, sizeof link, "/proc/self/fd/%d", dirfd);
            ssize_t n = readlink(link, buf, sizeof buf - 1);
            if (n <= 0)
                return false;
            buf[n] = 0;
        }
        base = buf;
        base += "/";
    }
    const std::string p = normalize(base + path);
    return p.size() > g_scratch.size() && p.compare(0, g_scratch.size(), g_scratch) == 0
           && p[g_scratch.size()] == '/';
}

bool deny(int dirfd, const char *path)
{
    if (!g_on.load(std::memory_order_relaxed) || inside(dirfd, path))
        return false;
    errno = EACCES;
    return true;
}

bool writes(int flags)
{
    return (flags & O_ACCMODE) != O_RDONLY || (flags & (O_CREAT | O_TRUNC | O_TMPFILE)) != 0;
}

template <typename F>
F real(const char *name)
{
    return reinterpret_cast<F>(dlsym(RTLD_NEXT, name));
}

} // namespace

namespace fuzz {
void confineSetScratch(const char *dir) { g_scratch = dir; }
void confineBegin() { g_on.store(true); }
void confineEnd() { g_on.store(false); }
} // namespace fuzz

#define MODE_ARG(flags)                                                                            \
    mode_t mode = 0;                                                                               \
    if ((flags) & (O_CREAT | O_TMPFILE))                                                           \
    {                                                                                              \
        va_list ap;                                                                                \
        va_start(ap, flags);                                                                       \
        mode = static_cast<mode_t>(va_arg(ap, int));                                               \
        va_end(ap);                                                                                \
    }

// Upstream builds with hidden visibility; these must be exported so that
// libQt6Core's calls bind to them.
#pragma GCC visibility push(default)
extern "C" {

int open(const char *path, int flags, ...)
{
    MODE_ARG(flags)
    if (writes(flags) && deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, int, ...)>("open");
    return f(path, flags, mode);
}

int open64(const char *path, int flags, ...)
{
    MODE_ARG(flags)
    if (writes(flags) && deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, int, ...)>("open64");
    return f(path, flags, mode);
}

int openat(int dirfd, const char *path, int flags, ...)
{
    MODE_ARG(flags)
    if (writes(flags) && deny(dirfd, path))
        return -1;
    static auto f = real<int (*)(int, const char *, int, ...)>("openat");
    return f(dirfd, path, flags, mode);
}

int openat64(int dirfd, const char *path, int flags, ...)
{
    MODE_ARG(flags)
    if (writes(flags) && deny(dirfd, path))
        return -1;
    static auto f = real<int (*)(int, const char *, int, ...)>("openat64");
    return f(dirfd, path, flags, mode);
}

int creat(const char *path, mode_t mode)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, mode_t)>("creat");
    return f(path, mode);
}

int creat64(const char *path, mode_t mode)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, mode_t)>("creat64");
    return f(path, mode);
}

int mkdir(const char *path, mode_t mode)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, mode_t)>("mkdir");
    return f(path, mode);
}

int mkdirat(int dirfd, const char *path, mode_t mode)
{
    if (deny(dirfd, path))
        return -1;
    static auto f = real<int (*)(int, const char *, mode_t)>("mkdirat");
    return f(dirfd, path, mode);
}

int rmdir(const char *path)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *)>("rmdir");
    return f(path);
}

int unlink(const char *path)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *)>("unlink");
    return f(path);
}

int unlinkat(int dirfd, const char *path, int flags)
{
    if (deny(dirfd, path))
        return -1;
    static auto f = real<int (*)(int, const char *, int)>("unlinkat");
    return f(dirfd, path, flags);
}

int rename(const char *from, const char *to)
{
    if (deny(AT_FDCWD, from) || deny(AT_FDCWD, to))
        return -1;
    static auto f = real<int (*)(const char *, const char *)>("rename");
    return f(from, to);
}

int renameat(int fd1, const char *from, int fd2, const char *to)
{
    if (deny(fd1, from) || deny(fd2, to))
        return -1;
    static auto f = real<int (*)(int, const char *, int, const char *)>("renameat");
    return f(fd1, from, fd2, to);
}

int renameat2(int fd1, const char *from, int fd2, const char *to, unsigned int flags)
{
    if (deny(fd1, from) || deny(fd2, to))
        return -1;
    static auto f = real<int (*)(int, const char *, int, const char *, unsigned int)>("renameat2");
    return f(fd1, from, fd2, to, flags);
}

int link(const char *from, const char *to)
{
    if (deny(AT_FDCWD, from) || deny(AT_FDCWD, to))
        return -1;
    static auto f = real<int (*)(const char *, const char *)>("link");
    return f(from, to);
}

int linkat(int fd1, const char *from, int fd2, const char *to, int flags)
{
    if (deny(fd1, from) || deny(fd2, to))
        return -1;
    static auto f = real<int (*)(int, const char *, int, const char *, int)>("linkat");
    return f(fd1, from, fd2, to, flags);
}

int symlink(const char *target, const char *path)
{
    if (g_on.load())
    {
        errno = EACCES;
        return -1;
    }
    static auto f = real<int (*)(const char *, const char *)>("symlink");
    return f(target, path);
}

int symlinkat(const char *target, int dirfd, const char *path)
{
    if (g_on.load())
    {
        errno = EACCES;
        return -1;
    }
    static auto f = real<int (*)(const char *, int, const char *)>("symlinkat");
    return f(target, dirfd, path);
}

int truncate(const char *path, off_t len)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, off_t)>("truncate");
    return f(path, len);
}

int truncate64(const char *path, off64_t len)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, off64_t)>("truncate64");
    return f(path, len);
}

int chmod(const char *path, mode_t mode)
{
    if (deny(AT_FDCWD, path))
        return -1;
    static auto f = real<int (*)(const char *, mode_t)>("chmod");
    return f(path, mode);
}

int fchmodat(int dirfd, const char *path, mode_t mode, int flags)
{
    if (deny(dirfd, path))
        return -1;
    static auto f = real<int (*)(int, const char *, mode_t, int)>("fchmodat");
    return f(dirfd, path, mode, flags);
}

} // extern "C"
#pragma GCC visibility pop
