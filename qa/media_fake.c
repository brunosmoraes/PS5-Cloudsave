/* Exercise the production logic using temporary directories and a stub service. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>
/* The Windows test kit lacks the POSIX *at family. Track a small number of
 * directory handles for the test and reject reparse points. */
#define AT_FDCWD (-100)
#define AT_REMOVEDIR 1
#define O_DIRECTORY 0x10000000
#define O_NOFOLLOW 0x20000000
#define O_NONBLOCK 0
#define FIRST_DIR 4096
static char dirs[8][256];
static void path_of(char *out, int parent, const char *name) {
    assert(!strchr(name, '/') && !strchr(name, '\\'));
    const char *dir = parent == AT_FDCWD ? "." : dirs[parent - FIRST_DIR];
    int n = snprintf(out, 256, "%s/%s", dir, name);
    assert(n > 0 && n < 256);
}
static int test_openat(int parent, const char *name, int flags, int mode) {
    char path[256];
    path_of(path, parent, name);
    assert(flags & O_NOFOLLOW);
    DWORD attrs = GetFileAttributesA(path);
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) {
        errno = EACCES;
        return -1;
    }
    if (!(flags & O_DIRECTORY))
        return _open(path, (flags & ~O_NOFOLLOW) | _O_BINARY, mode);
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        errno = attrs == INVALID_FILE_ATTRIBUTES ? ENOENT : ENOTDIR;
        return -1;
    }
    for (int i = 0; i < 8; ++i) if (!dirs[i][0]) {
        strcpy(dirs[i], path);
        return FIRST_DIR + i;
    }
    abort();
}
static int test_close(int fd) {
    if (fd < FIRST_DIR) return _close(fd);
    assert(dirs[fd - FIRST_DIR][0]);
    dirs[fd - FIRST_DIR][0] = 0;
    return 0;
}
static int test_mkdirat(int parent, const char *name, int mode) {
    (void)mode;
    char path[256];
    path_of(path, parent, name);
    return _mkdir(path);
}
static int test_unlinkat(int parent, const char *name, int flags) {
    char path[256];
    path_of(path, parent, name);
    return flags == AT_REMOVEDIR ? _rmdir(path) : _unlink(path);
}
#define openat test_openat
#define close test_close
#define mkdirat test_mkdirat
#define unlinkat test_unlinkat
#endif
#define CLOUDSAVE_MEDIA_TEST 1
#include "../native/media.c"

static int initializes, registers, terminates, failure;
int sceAppInstUtilInitialize(void) {
    ++initializes;
    return failure == CS_MEDIA_INIT;
}
int sceAppInstUtilAppInstallTitleDir(const char *title, const char *root, void *option) {
    assert(!strcmp(title, "CSAV07079") && !strcmp(root, "user/app/") && !option);
    ++registers;
    return failure == CS_MEDIA_REGISTER;
}
int sceAppInstUtilTerminate(void) {
    ++terminates;
    return 0;
}
int main(int argc, char **argv) {
    assert(argc == 2);
    failure = atoi(argv[1]);
    int result = cs_install_media();
    assert(result == failure);
    assert(initializes == (result == 0 || result == CS_MEDIA_INIT || result == CS_MEDIA_REGISTER));
    assert(registers == (result == 0 || result == CS_MEDIA_REGISTER));
    assert(terminates == registers);
#ifdef _WIN32
    for (int i = 0; i < 8; ++i) assert(!dirs[i][0]);
#endif
    return 0;
}
