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
/* Windows test stubs use the same relative paths as the production module. */
#define O_NOFOLLOW 0x20000000
#define O_NONBLOCK 0
static int test_lstat(const char *path,struct stat *s) {
    DWORD attrs=GetFileAttributesA(path);
    if (attrs!=INVALID_FILE_ATTRIBUTES && (attrs&FILE_ATTRIBUTE_REPARSE_POINT)) {
        errno=EACCES;
        return -1;
    }
    return stat(path,s);
}
static int test_open(const char *path,int flags,int mode) {
    assert(flags&O_NOFOLLOW);
    return _open(path,(flags&~O_NOFOLLOW)|_O_BINARY,mode);
}
#define lstat test_lstat
#define open test_open
#define mkdir(path,mode) _mkdir(path)
#endif
#define RTLD_LAZY 1
static void *dlopen(const char *, int);
static void *dlsym(void *, const char *);
static int dlclose(void *);
#define CLOUDSAVE_MEDIA_TEST 1
#include "../native/media.c"

static int initializes, registers, terminates, failure;
static int no_title, rescans;
static int ipmi, app, opens, symbols, traces, init_end, reg_end, term_end;
static const char *last;
enum { INIT_ERROR = -1801, REGISTER_ERROR = -1802 };
void cs_media_trace(const char *stage, int code) {
    assert(stage && strlen(stage) < 32 && strspn(stage, "ABCDEFGHIJKLMNOPQRSTUVWXYZ_") == strlen(stage));
    last = stage;
    if (!strcmp(stage, "APP_RESOLVED")) {
        assert(code == (failure >= CS_MEDIA_IPMI_LIB ? failure : 0));
        ++traces;
    } else if (!strcmp(stage, "INIT_END")) {
        assert(code == (failure == CS_MEDIA_INIT ? INIT_ERROR : 0));
        ++init_end;
    } else if (!strcmp(stage, "REGISTER_END")) {
        assert(code == (failure == CS_MEDIA_REGISTER ? REGISTER_ERROR : 0));
        ++reg_end;
    } else if (!strcmp(stage, "TERM_END")) {
        assert(code == 0);
        ++term_end;
    }
}
static int initialize(void) {
    assert(!strcmp(last, "INIT_BEGIN"));
    ++initializes;
    return failure == CS_MEDIA_INIT ? INIT_ERROR : 0;
}
static int register_title(const char *title, const char *root, void *option) {
    assert(!strcmp(last, "REGISTER_BEGIN") && init_end == 1);
    assert(!strcmp(title, "CSAV07079") && !strcmp(root, "user/app/") && !option);
    ++registers;
    return failure == CS_MEDIA_REGISTER ? REGISTER_ERROR : 0;
}
#ifdef CLOUDSAVE_MEDIA_RESCAN
static int rescan(void *option) {
    assert(no_title && !option && !strcmp(last,"RESCAN_BEGIN") && init_end == 1);
    ++registers;
    ++rescans;
    return failure == CS_MEDIA_REGISTER ? REGISTER_ERROR : 0;
}
#endif
static int terminate(void) {
    assert(!strcmp(last, "TERM_BEGIN") && init_end == 1);
    ++terminates;
    return 0;
}
static void *dlopen(const char *name, int flags) {
    assert(flags == RTLD_LAZY);
    ++opens;
    if (opens == 1) {
        assert(!strcmp(name, "libSceIpmi.sprx") && !strcmp(last, "IPMI_LOAD"));
        if (failure == CS_MEDIA_IPMI_LIB) return NULL;
        ipmi = 1;
        return &ipmi;
    }
    assert(opens == 2 && ipmi && !strcmp(name, "libSceAppInstUtil.sprx") && !strcmp(last, "APP_LOAD"));
    if (failure == CS_MEDIA_APP_LIB) return NULL;
    app = 1;
    return &app;
}
static void *dlsym(void *handle, const char *name) {
    assert(handle == &app && app && ipmi && !strcmp(last, "APP_SYMBOLS"));
    ++symbols;
    if (!strcmp(name, "sceAppInstUtilInitialize"))
        return failure == CS_MEDIA_INIT_API ? NULL : (void *)initialize;
    if (!strcmp(name, "sceAppInstUtilAppInstallTitleDir"))
        return no_title || failure == CS_MEDIA_REGISTER_API ? NULL : (void *)register_title;
#ifdef CLOUDSAVE_MEDIA_RESCAN
    if (!strcmp(name, "sceAppInstUtilAppInstallAll")) {
        assert(no_title);
        return failure == CS_MEDIA_REGISTER_API ? NULL : (void *)rescan;
    }
#endif
    assert(!strcmp(name, "sceAppInstUtilTerminate"));
    return failure == CS_MEDIA_TERM_API ? NULL : (void *)terminate;
}
static int dlclose(void *handle) {
    assert(ipmi && handle == (app ? &app : &ipmi));
    *(int *)handle = 0;
    return 0;
}
int main(int argc, char **argv) {
    assert(argc == 2 || argc == 3);
    no_title = argc==3;
    failure = atoi(argv[1]);
    int result = cs_install_media();
    assert(result == failure);
    assert(initializes == (result == 0 || result == CS_MEDIA_INIT || result == CS_MEDIA_REGISTER));
    assert(registers == (result == 0 || result == CS_MEDIA_REGISTER));
    assert(terminates == registers);
    assert(!ipmi && !app && traces == (initializes || failure >= CS_MEDIA_IPMI_LIB));
    assert(opens == (failure == CS_MEDIA_IPMI_LIB ? 1 : traces * 2));
    assert(rescans == no_title * registers);
    assert(symbols == (failure >= CS_MEDIA_INIT_API ? failure - CS_MEDIA_INIT_API + 1 : initializes * 3)
           + (no_title && (initializes || failure >= CS_MEDIA_REGISTER_API)));
    assert(init_end == initializes && reg_end == registers && term_end == terminates);

    return 0;
}
