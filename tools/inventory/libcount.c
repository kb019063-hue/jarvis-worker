// libcount.c -- the syscall-counting interposer of the kernel-call inventory
// (step 1 of docs/tasks/1368-a-page-is-parsed-and-run-with-the-users-own-rights.md).
//
// `strace -f -c` is the tool the task asks for, but it needs ptrace, which an
// unprivileged environment (CI, an agent's sandbox) often has no right to use.
// This library is the measure that needs no privilege: run with
// `LD_PRELOAD=...libcount.so`, it interposes the kernel-facing calls the engine
// makes through libc and counts them, with a path class per call (page, fonts,
// etc, usr, ...) and details for sockets, DNS, exec and dlopen. The runner is
// `python3 tools/inventory/run_inventory.py`, which compiles this file, runs
// the corpora and writes the table.
//
// What it does not see (the same is true of any interposer): calls libc makes
// with a direct `syscall` instruction (mmap and futex of the allocator and the
// threads, the vDSO clocks, `getdents64` behind `readdir`) and anything a page
// reaches without libc. The table is therefore the security-relevant surface
// -- what a broker is asked for, or a seccomp filter denies -- not the whole
// `-c` dump. The filter of step 4 is cut from this table plus the libc core
// (brk, mmap, munmap, mprotect, futex, clock, rt_sig*).
//
// A run is counted from process start to exit: dynamic-linker start-up and the
// engine's own static initialisers included, the same thing `strace -c` on a
// fresh process reports. run_inventory.py also runs one empty page, so the
// engine's start-up alone has a line of its own to be read against the pages.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/stat.h>
#include <limits.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <spawn.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

// ---------------------------------------------------------------- the tables

#define DETAIL_CAP 512

typedef struct { char *key; unsigned long count; } Bucket;

// One bucket list per kind of detail; a call with no detail of its kind has
// only a total and a path class. `g_paths` keys are "call@class"
// ("openat@fonts"), one list for every call that takes a pathname.
static Bucket g_calls[DETAIL_CAP];        static int g_calls_n;
static Bucket g_paths[DETAIL_CAP];        static int g_paths_n;
static Bucket g_dlopen[DETAIL_CAP];       static int g_dlopen_n;
static Bucket g_socket[DETAIL_CAP];       static int g_socket_n;
static Bucket g_connect[DETAIL_CAP];      static int g_connect_n;
static Bucket g_getaddrinfo[DETAIL_CAP];  static int g_getaddrinfo_n;
static Bucket g_exec[DETAIL_CAP];         static int g_exec_n;
static Bucket g_where[DETAIL_CAP];        static int g_where_n;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_page_dir[PATH_MAX] = "";
static char g_out_dir[PATH_MAX] = "";
static char g_cwd[PATH_MAX] = "";
static char g_label[256] = "";
static char g_exe[PATH_MAX] = "";
static __thread int g_deep;   // note() under note() (malloc calls mmap): count once
static int g_writing;         // the exit write goes through open() too

static Bucket *bucket_get(Bucket *table, int *n, const char *key)
{
    for (int i = 0; i < *n; i++)
        if (strcmp(table[i].key, key) == 0)
            return &table[i];
    if (*n >= DETAIL_CAP)
        return NULL;
    char *copy = strdup(key);
    if (!copy)
        return NULL;
    Bucket *b = &table[(*n)++];
    b->key = copy;
    b->count = 0;
    return b;
}

// The path class of an absolute pathname: what the kernel would be asked
// about. First match wins; "fonts" comes before "usr", "etc" and "home" so
// the table can say which calls come from the fonts, as the task asks.
static const char *classify_absolute(const char *path)
{
    if (strstr(path, "font") || strstr(path, "Font"))
        return "fonts";
    if (g_page_dir[0] && strncmp(path, g_page_dir, strlen(g_page_dir)) == 0)
        return "page";
    if (g_out_dir[0] && strncmp(path, g_out_dir, strlen(g_out_dir)) == 0)
        return "out";   // the inventory's own outputs (a --render-bmp, the report)
    if (g_cwd[0] && strncmp(path, g_cwd, strlen(g_cwd)) == 0)
        return "cwd";   // the engine's own outputs (a --render-bmp, caches)
    static const char *const prefixes[] = { "/etc/", "/usr/", "/var/", "/proc/",
                                            "/sys/", "/dev/", "/tmp/" };
    static const char *const names[] = { "etc", "usr", "var", "proc", "sys", "dev", "tmp" };
    for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); i++)
        if (strncmp(path, prefixes[i], strlen(prefixes[i])) == 0)
            return names[i];
    const char *home = getenv("HOME");
    if (home && *home && strncmp(path, home, strlen(home)) == 0)
        return "home";
    return "other";
}

// The path class of a pathname: the relative ones are the same file as their
// absolute self (the engine is handed the page as a relative path), so they
// are classified in their absolute form.
static const char *classify(const char *path)
{
    if (!path || !*path)
        return "?";
    if (path[0] != '/') {
        char abs[PATH_MAX];
        if (g_cwd[0]
            && snprintf(abs, sizeof(abs), "%s/%s", g_cwd, path) < (int)sizeof(abs))
            return classify_absolute(abs);
        return "relative";
    }
    return classify_absolute(path);
}

static void note(const char *call, const char *path, const char *detail)
{
    if (g_writing || g_deep)
        return;
    g_deep = 1;
    pthread_mutex_lock(&g_lock);
    Bucket *b = bucket_get(g_calls, &g_calls_n, call);
    if (b)
        b->count++;
    if (path && *path) {
        char key[PATH_MAX + 64];
        snprintf(key, sizeof(key), "%s@%s", call, classify(path));
        Bucket *p = bucket_get(g_paths, &g_paths_n, key);
        if (p)
            p->count++;
    }
    if (detail && *detail) {
        Bucket *table = NULL;
        int *n = NULL;
        if (strcmp(call, "dlopen") == 0) { table = g_dlopen; n = &g_dlopen_n; }
        else if (strcmp(call, "socket") == 0 || strcmp(call, "socketpair") == 0)
            { table = g_socket; n = &g_socket_n; }
        else if (strcmp(call, "connect") == 0) { table = g_connect; n = &g_connect_n; }
        else if (strcmp(call, "getaddrinfo") == 0) { table = g_getaddrinfo; n = &g_getaddrinfo_n; }
        else if (strncmp(call, "exec-", 5) == 0 || strcmp(call, "system") == 0
                 || strcmp(call, "popen") == 0) { table = g_exec; n = &g_exec_n; }
        if (table) {
            Bucket *d = bucket_get(table, n, detail);
            if (d)
                d->count++;
        }
    }
    if (path && *path) {
        // Where outside the page and the fonts: the full pathname of every
        // call into the classes a sandbox has to decide about.
        const char *cls = classify(path);
        if (strcmp(cls, "page") != 0 && strcmp(cls, "fonts") != 0
            && strcmp(cls, "out") != 0 && strcmp(cls, "?") != 0) {
            char wkey[2 * PATH_MAX];
            snprintf(wkey, sizeof(wkey), "%s: %s", call, path);
            Bucket *w = bucket_get(g_where, &g_where_n, wkey);
            if (w)
                w->count++;
        }
    }
    pthread_mutex_unlock(&g_lock);
    g_deep = 0;
}

// --------------------------------------------------------------- the helpers

#define INTERPOSE(name, ret, sig, args, patharg)                            \
    static ret (*real_##name) sig;                                          \
    ret name sig                                                            \
    {                                                                       \
        if (!real_##name)                                                   \
            real_##name = dlsym(RTLD_NEXT, #name);                          \
        if (!real_##name) {                                                 \
            errno = ENOSYS;                                                 \
            return (ret)-1;                                                 \
        }                                                                   \
        note(#name, (patharg), NULL);                                       \
        return real_##name args;                                            \
    }

static const char *domain_name(int domain)
{
    switch (domain) {
    case AF_UNIX: return "AF_UNIX";
    case AF_INET: return "AF_INET";
    case AF_INET6: return "AF_INET6";
    case AF_NETLINK: return "AF_NETLINK";
    default: return "other";
    }
}

static const char *socktype_name(int type)
{
    switch (type & ~(SOCK_CLOEXEC | SOCK_NONBLOCK)) {
    case SOCK_STREAM: return "SOCK_STREAM";
    case SOCK_DGRAM: return "SOCK_DGRAM";
    case SOCK_RAW: return "SOCK_RAW";
    case SOCK_SEQPACKET: return "SOCK_SEQPACKET";
    default: return "other";
    }
}

static void address_text(const struct sockaddr *sa, char *out, size_t size)
{
    if (!sa) { snprintf(out, size, "(null)"); return; }
    if (sa->sa_family == AF_UNIX) {
        const struct sockaddr_un *un = (const struct sockaddr_un *)sa;
        snprintf(out, size, "unix:%s", un->sun_path[0] ? un->sun_path : "(abstract)");
    } else if (sa->sa_family == AF_INET) {
        const struct sockaddr_in *in4 = (const struct sockaddr_in *)sa;
        char ip[INET_ADDRSTRLEN] = "";
        inet_ntop(AF_INET, &in4->sin_addr, ip, sizeof(ip));
        snprintf(out, size, "%s:%u", ip, (unsigned)ntohs(in4->sin_port));
    } else if (sa->sa_family == AF_INET6) {
        const struct sockaddr_in6 *in6 = (const struct sockaddr_in6 *)sa;
        char ip[INET6_ADDRSTRLEN] = "";
        inet_ntop(AF_INET6, &in6->sin6_addr, ip, sizeof(ip));
        snprintf(out, size, "[%s]:%u", ip, (unsigned)ntohs(in6->sin6_port));
    } else {
        snprintf(out, size, "family:%d", sa->sa_family);
    }
}

// A pathname relative to a directory fd (fontconfig enumerates the fonts of
// /usr/share/fonts through one) is classified as the file it names: the fd's
// directory is read through /proc/self/fd and prefixed.
static char g_dirfd_buf[2 * PATH_MAX];

static const char *resolve_dirfd(int dirfd, const char *path)
{
    if (path && path[0] != '/' && dirfd >= 0 && dirfd != AT_FDCWD) {
        char fdpath[32];
        char target[PATH_MAX];
        snprintf(fdpath, sizeof(fdpath), "/proc/self/fd/%d", dirfd);
        ssize_t n = syscall(SYS_readlink, fdpath, target, sizeof(target) - 1);
        if (n > 0 && (size_t)n < sizeof(target)) {
            target[n] = '\0';
            snprintf(g_dirfd_buf, sizeof(g_dirfd_buf), "%s/%s", target, path);
            return g_dirfd_buf;
        }
    }
    return path;
}

// ------------------------------------------------------------ the interposer

// open(2) and its variants: the O_CREAT mode argument is variadic. fopen and
// opendir are counted on top of the openat underneath them -- the two layers
// both appear, so the family total is attempts through any libc layer, while
// the kernel's own call is openat either way.
static int (*real_open)(const char *, int, ...);
static int (*real_open64)(const char *, int, ...);
static int (*real_openat)(int, const char *, int, ...);
static int (*real_openat64)(int, const char *, int, ...);
static FILE *(*real_fopen)(const char *, const char *);
static FILE *(*real_fopen64)(const char *, const char *);

static void open_init(void)
{
    real_open = dlsym(RTLD_NEXT, "open");
    real_open64 = dlsym(RTLD_NEXT, "open64");
    real_openat = dlsym(RTLD_NEXT, "openat");
    real_openat64 = dlsym(RTLD_NEXT, "openat64");
    real_fopen = dlsym(RTLD_NEXT, "fopen");
    real_fopen64 = dlsym(RTLD_NEXT, "fopen64");
}

int open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    if (!real_open)
        open_init();
    note("open", path, NULL);
    if (flags & (O_WRONLY | O_RDWR))
        note("open-w", path, NULL);
    return flags & O_CREAT ? real_open(path, flags, mode) : real_open(path, flags);
}

int open64(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    if (!real_open64)
        open_init();
    note("open64", path, NULL);
    if (flags & (O_WRONLY | O_RDWR))
        note("open64-w", path, NULL);
    return flags & O_CREAT ? real_open64(path, flags, mode) : real_open64(path, flags);
}

int openat(int dirfd, const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    if (!real_openat)
        open_init();
    note("openat", resolve_dirfd(dirfd, path), NULL);
    if (flags & (O_WRONLY | O_RDWR))
        note("openat-w", path, NULL);
    return flags & O_CREAT ? real_openat(dirfd, path, flags, mode)
                           : real_openat(dirfd, path, flags);
}

int openat64(int dirfd, const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    if (!real_openat64)
        open_init();
    note("openat64", resolve_dirfd(dirfd, path), NULL);
    if (flags & (O_WRONLY | O_RDWR))
        note("openat64-w", path, NULL);
    return flags & O_CREAT ? real_openat64(dirfd, path, flags, mode)
                           : real_openat64(dirfd, path, flags);
}

FILE *fopen(const char *path, const char *mode)
{
    if (!real_fopen)
        open_init();
    note("fopen", path, NULL);
    if (mode && (mode[0] == 'w' || mode[0] == 'a'))
        note("fopen-w", path, NULL);
    return real_fopen(path, mode);
}

FILE *fopen64(const char *path, const char *mode)
{
    if (!real_fopen64)
        open_init();
    note("fopen64", path, NULL);
    if (mode && (mode[0] == 'w' || mode[0] == 'a'))
        note("fopen64-w", path, NULL);
    return real_fopen64(path, mode);
}

// The stat family: existence checks and metadata, read-only but part of what
// a page's process may learn about the user's disk.
INTERPOSE(stat, int, (const char *path, struct stat *st), (path, st), path)
INTERPOSE(stat64, int, (const char *path, struct stat64 *st), (path, st), path)
INTERPOSE(lstat, int, (const char *path, struct stat *st), (path, st), path)
INTERPOSE(lstat64, int, (const char *path, struct stat64 *st), (path, st), path)
INTERPOSE(opendir, DIR *, (const char *path), (path), path)
INTERPOSE(readlink, ssize_t, (const char *path, char *buf, size_t size), (path, buf, size), path)
INTERPOSE(truncate, int, (const char *path, off_t length), (path, length), path)

int fstatat(int dirfd, const char *path, struct stat *st, int flags)
{
    static int (*real_fstatat)(int, const char *, struct stat *, int);
    if (!real_fstatat)
        real_fstatat = dlsym(RTLD_NEXT, "fstatat");
    note("fstatat", path, NULL);
    return real_fstatat(dirfd, path, st, flags);
}

int fstatat64(int dirfd, const char *path, struct stat64 *st, int flags)
{
    static int (*real_fstatat64)(int, const char *, struct stat64 *, int);
    if (!real_fstatat64)
        real_fstatat64 = dlsym(RTLD_NEXT, "fstatat64");
    note("fstatat64", path, NULL);
    return real_fstatat64(dirfd, path, st, flags);
}

int statx(int dirfd, const char *path, int flags, unsigned int mask, struct statx *stx)
{
    static int (*real_statx)(int, const char *, int, unsigned int, struct statx *);
    if (!real_statx)
        real_statx = dlsym(RTLD_NEXT, "statx");
    note("statx", path, NULL);
    return real_statx(dirfd, path, flags, mask, stx);
}

// Mutations: what only a write-righted process may do.
INTERPOSE(unlink, int, (const char *path), (path), path)
INTERPOSE(mkdir, int, (const char *path, mode_t mode), (path, mode), path)
INTERPOSE(rmdir, int, (const char *path), (path), path)
INTERPOSE(rename, int, (const char *from, const char *to), (from, to), from)
INTERPOSE(chmod, int, (const char *path, mode_t mode), (path, mode), path)
INTERPOSE(link, int, (const char *from, const char *to), (from, to), from)
INTERPOSE(symlink, int, (const char *from, const char *to), (from, to), to)
INTERPOSE(unlinkat, int, (int dirfd, const char *path, int flags), (dirfd, path, flags), path)
INTERPOSE(mkdirat, int, (int dirfd, const char *path, mode_t mode), (dirfd, path, mode), path)
INTERPOSE(renameat, int, (int oldfd, const char *from, int newfd, const char *to),
          (oldfd, from, newfd, to), from)
INTERPOSE(fchmodat, int, (int dirfd, const char *path, mode_t mode, int flags),
          (dirfd, path, mode, flags), path)

// The network.
int socket(int domain, int type, int protocol)
{
    static int (*real_socket)(int, int, int);
    if (!real_socket)
        real_socket = dlsym(RTLD_NEXT, "socket");
    char detail[64];
    snprintf(detail, sizeof(detail), "%s %s", domain_name(domain), socktype_name(type));
    note("socket", NULL, detail);
    return real_socket(domain, type, protocol);
}

int socketpair(int domain, int type, int protocol, int fds[2])
{
    static int (*real_socketpair)(int, int, int, int[2]);
    if (!real_socketpair)
        real_socketpair = dlsym(RTLD_NEXT, "socketpair");
    char detail[64];
    snprintf(detail, sizeof(detail), "%s %s", domain_name(domain), socktype_name(type));
    note("socketpair", NULL, detail);
    return real_socketpair(domain, type, protocol, fds);
}

int connect(int fd, const struct sockaddr *addr, socklen_t len)
{
    static int (*real_connect)(int, const struct sockaddr *, socklen_t);
    if (!real_connect)
        real_connect = dlsym(RTLD_NEXT, "connect");
    char target[256];
    address_text(addr, target, sizeof(target));
    note("connect", NULL, target);
    return real_connect(fd, addr, len);
}

INTERPOSE(bind, int, (int fd, const struct sockaddr *addr, socklen_t len), (fd, addr, len), NULL)
INTERPOSE(listen, int, (int fd, int backlog), (fd, backlog), NULL)
INTERPOSE(accept, int, (int fd, struct sockaddr *addr, socklen_t *len), (fd, addr, len), NULL)
INTERPOSE(accept4, int, (int fd, struct sockaddr *addr, socklen_t *len, int flags),
          (fd, addr, len, flags), NULL)

int getaddrinfo(const char *node, const char *service, const struct addrinfo *hints,
                struct addrinfo **res)
{
    static int (*real_getaddrinfo)(const char *, const char *, const struct addrinfo *,
                                   struct addrinfo **);
    if (!real_getaddrinfo)
        real_getaddrinfo = dlsym(RTLD_NEXT, "getaddrinfo");
    note("getaddrinfo", NULL, node ? node : "(null)");
    return real_getaddrinfo(node, service, hints, res);
}

INTERPOSE(gethostbyname, struct hostent *, (const char *name), (name), NULL)

// Process start and dynamic loading. Calls through the wrapper keep their
// semantics; the detail is what was asked to be run or loaded.
int execve(const char *path, char *const argv[], char *const envp[])
{
    static int (*real_execve)(const char *, char *const[], char *const[]);
    if (!real_execve)
        real_execve = dlsym(RTLD_NEXT, "execve");
    note("exec-execve", path, path);
    return real_execve(path, argv, envp);
}

int execvp(const char *file, char *const argv[])
{
    static int (*real_execvp)(const char *, char *const[]);
    if (!real_execvp)
        real_execvp = dlsym(RTLD_NEXT, "execvp");
    note("exec-execvp", file, file);
    return real_execvp(file, argv);
}

int posix_spawn(pid_t *pid, const char *file, const posix_spawn_file_actions_t *actions,
                const posix_spawnattr_t *attr, char *const argv[], char *const envp[])
{
    static int (*real_spawn)(pid_t *, const char *, const posix_spawn_file_actions_t *,
                             const posix_spawnattr_t *, char *const[], char *const[]);
    if (!real_spawn)
        real_spawn = dlsym(RTLD_NEXT, "posix_spawn");
    note("exec-posix_spawn", file, *file ? file : "(null)"); /* file is nonnull by contract */
    return real_spawn(pid, file, actions, attr, argv, envp);
}

int posix_spawnp(pid_t *pid, const char *file, const posix_spawn_file_actions_t *actions,
                 const posix_spawnattr_t *attr, char *const argv[], char *const envp[])
{
    static int (*real_spawnp)(pid_t *, const char *, const posix_spawn_file_actions_t *,
                              const posix_spawnattr_t *, char *const[], char *const[]);
    if (!real_spawnp)
        real_spawnp = dlsym(RTLD_NEXT, "posix_spawnp");
    note("exec-posix_spawnp", file, *file ? file : "(null)"); /* file is nonnull by contract */
    return real_spawnp(pid, file, actions, attr, argv, envp);
}

int fork(void)
{
    static int (*real_fork)(void);
    if (!real_fork)
        real_fork = dlsym(RTLD_NEXT, "fork");
    note("exec-fork", NULL, "fork");
    return real_fork();
}

int system(const char *command)
{
    static int (*real_system)(const char *);
    if (!real_system)
        real_system = dlsym(RTLD_NEXT, "system");
    note("system", NULL, command ? command : "(null)");
    return real_system(command);
}

FILE *popen(const char *command, const char *mode)
{
    static FILE *(*real_popen)(const char *, const char *);
    if (!real_popen)
        real_popen = dlsym(RTLD_NEXT, "popen");
    note("popen", NULL, command ? command : "(null)");
    return real_popen(command, mode);
}

void *dlopen(const char *name, int flags)
{
    static void *(*real_dlopen)(const char *, int);
    if (!real_dlopen)
        real_dlopen = dlsym(RTLD_NEXT, "dlopen");
    note("dlopen", name, name ? name : "(null)");
    return real_dlopen(name, flags);
}

int dlclose(void *handle)
{
    static int (*real_dlclose)(void *);
    if (!real_dlclose)
        real_dlclose = dlsym(RTLD_NEXT, "dlclose");
    note("dlclose", NULL, NULL);
    return real_dlclose(handle);
}

// Memory and threads. The allocator's mmap is anonymous and uninteresting; a
// file-backed or executable mapping (a decoder mmapping an image, a JIT) is
// exactly what a sandbox has to think about.
void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset)
{
    static void *(*real_mmap)(void *, size_t, int, int, int, off_t);
    if (!real_mmap)
        real_mmap = dlsym(RTLD_NEXT, "mmap");
    if (flags & MAP_ANONYMOUS)
        note("mmap-anon", NULL, NULL);
    else if (fd >= 0) {
        note("mmap-file", NULL, NULL);
        if (prot & PROT_EXEC)
            note("mmap-exec", NULL, NULL);
    }
    return real_mmap(addr, length, prot, flags, fd, offset);
}

void *mmap64(void *addr, size_t length, int prot, int flags, int fd, off_t offset)
{
    static void *(*real_mmap64)(void *, size_t, int, int, int, off_t);
    if (!real_mmap64)
        real_mmap64 = dlsym(RTLD_NEXT, "mmap64");
    if (flags & MAP_ANONYMOUS)
        note("mmap-anon", NULL, NULL);
    else if (fd >= 0) {
        note("mmap-file", NULL, NULL);
        if (prot & PROT_EXEC)
            note("mmap-exec", NULL, NULL);
    }
    return real_mmap64(addr, length, prot, flags, fd, offset);
}

int pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *),
                   void *arg)
{
    static int (*real_create)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
    if (!real_create)
        real_create = dlsym(RTLD_NEXT, "pthread_create");
    note("pthread_create", NULL, NULL);
    return real_create(thread, attr, start, arg);
}

// The pipes, waits and event loops of a run, if it has any.
INTERPOSE(pipe, int, (int fds[2]), (fds), NULL)
INTERPOSE(pipe2, int, (int fds[2], int flags), (fds, flags), NULL)
INTERPOSE(eventfd, int, (unsigned int initval, int flags), (initval, flags), NULL)
INTERPOSE(epoll_create, int, (int size), (size), NULL)
INTERPOSE(epoll_create1, int, (int flags), (flags), NULL)

// ------------------------------------------------------------ the exit write

static void json_escape(FILE *out, const char *s)
{
    fputc('"', out);
    for (const unsigned char *p = (const unsigned char *)s; p && *p; p++) {
        if (*p == '"' || *p == '\\')
            fprintf(out, "\\%c", *p);
        else if (*p < 0x20)
            fprintf(out, "\\" "u%04x", *p);
        else
            fputc(*p, out);
    }
    fputc('"', out);
}

static void json_buckets(FILE *out, const char *name, const Bucket *table, int n)
{
    fprintf(out, "  \"%s\": {", name);
    for (int i = 0; i < n; i++) {
        if (i)
            fputs(", ", out);
        json_escape(out, table[i].key);
        fprintf(out, ": %lu", table[i].count);
    }
    fputs("}", out);
}

static void write_report(void)
{
    if (g_writing)
        return;
    g_writing = 1;   // fopen below is interposed; note() stays out
    const char *out_path = getenv("LITEBIRD_INVENTORY_OUT");
    if (!out_path || !*out_path)
        out_path = "/tmp/litebird-inventory.json";
    FILE *out = fopen(out_path, "w");
    if (!out)
        return;
    fputs("{\n", out);
    fprintf(out, "  \"label\": ");
    json_escape(out, g_label);
    fputs(",\n  \"exe\": ", out);
    json_escape(out, g_exe);
    fputs(",\n  \"cwd\": ", out);
    json_escape(out, g_cwd);
    fputs(",\n  \"page_dir\": ", out);
    json_escape(out, g_page_dir);
    fputs(",\n", out);
    json_buckets(out, "calls", g_calls, g_calls_n);
    fputs(",\n", out);
    json_buckets(out, "paths", g_paths, g_paths_n);
    fputs(",\n", out);
    json_buckets(out, "dlopen", g_dlopen, g_dlopen_n);
    fputs(",\n", out);
    json_buckets(out, "socket", g_socket, g_socket_n);
    fputs(",\n", out);
    json_buckets(out, "connect", g_connect, g_connect_n);
    fputs(",\n", out);
    json_buckets(out, "getaddrinfo", g_getaddrinfo, g_getaddrinfo_n);
    fputs(",\n", out);
    json_buckets(out, "exec", g_exec, g_exec_n);
    fputs(",\n", out);
    json_buckets(out, "where", g_where, g_where_n);
    fputs("\n}\n", out);
    fclose(out);
}

__attribute__((constructor(101))) static void libcount_init(void)
{
    const char *label = getenv("LITEBIRD_INVENTORY_LABEL");
    if (label)
        snprintf(g_label, sizeof(g_label), "%s", label);
    const char *page = getenv("LITEBIRD_INVENTORY_PAGE_DIR");
    if (page)
        snprintf(g_page_dir, sizeof(g_page_dir), "%s", page);
    const char *outdir = getenv("LITEBIRD_INVENTORY_OUT_DIR");
    if (outdir)
        snprintf(g_out_dir, sizeof(g_out_dir), "%s", outdir);
    if (!getcwd(g_cwd, sizeof(g_cwd)))
        g_cwd[0] = '\0';
    // /proc/self/exe, without going through the counted readlink:
    ssize_t n = syscall(SYS_readlink, "/proc/self/exe", g_exe, sizeof(g_exe) - 1);
    if (n < 0)
        g_exe[0] = '\0';
    else
        g_exe[n] = '\0';
    atexit(write_report);
}
