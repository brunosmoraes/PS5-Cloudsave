/* Write only CloudSave's own browser tile. System-wide rescan is opt-in. */
#include "media.h"
#include "media_assets.h"
#include "media_trace.h"
#ifndef CLOUDSAVE_MEDIA_TEST
#include <dlfcn.h>
#endif
#include <errno.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define TITLE "CSAV07079"
#define RECEIPT "media-" TITLE ".ok"
#ifdef CLOUDSAVE_MEDIA_TEST
#define ROOT ""
#else
#define ROOT "/"
#endif

struct Installer {
    void *ipmi, *app;
    int (*initialize)(void);
    int (*register_title)(const char *, const char *, void *);
#ifdef CLOUDSAVE_MEDIA_RESCAN
    int (*rescan)(void *);
#endif
    int (*terminate)(void);
};

/* Resolve all required APIs before writing any assets. */
static int load_installer(struct Installer *api) {
    cs_media_trace("IPMI_LOAD", 0);
    api->ipmi = dlopen("libSceIpmi.sprx", RTLD_LAZY);
    if (!api->ipmi) return CS_MEDIA_IPMI_LIB;
    cs_media_trace("APP_LOAD", 0);
    api->app = dlopen("libSceAppInstUtil.sprx", RTLD_LAZY);
    if (!api->app) return CS_MEDIA_APP_LIB;
    cs_media_trace("APP_SYMBOLS", 0);
    api->initialize = dlsym(api->app, "sceAppInstUtilInitialize");
    if (!api->initialize) return CS_MEDIA_INIT_API;
    api->register_title = dlsym(api->app, "sceAppInstUtilAppInstallTitleDir");
    if (!api->register_title) {
#ifdef CLOUDSAVE_MEDIA_RESCAN
        api->rescan = dlsym(api->app, "sceAppInstUtilAppInstallAll");
        if (!api->rescan) return CS_MEDIA_REGISTER_API;
#else
        return CS_MEDIA_REGISTER_API;
#endif
    }
    api->terminate = dlsym(api->app, "sceAppInstUtilTerminate");
    if (!api->terminate) return CS_MEDIA_TERM_API;
    return 0;
}

#define USER_ROOT ROOT "user"
#define APP_ROOT USER_ROOT "/app"
#define APP_DIR APP_ROOT "/" TITLE
#define SYS_DIR APP_DIR "/sce_sys"
#define STATE ROOT "data/CloudSave"
#define RECORD STATE "/" RECEIPT
#define PARAM SYS_DIR "/param.json"
#define ICON SYS_DIR "/icon0.png"

/* All paths are literals. Verify the directory chain and never replace files. */
static int directory(const char *path) {
    struct stat st;
    if (lstat(path, &st)) {
        int error = errno;
        if (error == ENOENT) return 0;
        cs_media_trace("DIR_STAT", error);
        return -1;
    }
    return S_ISDIR(st.st_mode) ? 1 : -1;
}

static int roots_ok(void) {
    return directory(USER_ROOT) == 1 && directory(APP_ROOT) == 1 &&
           directory(ROOT "data") == 1 && directory(STATE) == 1;
}

static int matches(const char *path, const unsigned char *data, size_t size) {
    struct stat st;
    if (lstat(path, &st)) {
        int error = errno;
        if (error == ENOENT) return 0;
        cs_media_trace("FILE_STAT", error);
        return -1;
    }
    if (!S_ISREG(st.st_mode) || st.st_nlink != 1 || st.st_size != (off_t)size) return -1;
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK, 0);
    if (fd < 0) { cs_media_trace("FILE_OPEN", errno); return -1; }
    unsigned char block[1024];
    size_t pos = 0;
    while (pos < size) {
        ssize_t n = read(fd, block, size-pos < sizeof block ? size-pos : sizeof block);
        if (n <= 0 || memcmp(data+pos, block, (size_t)n)) break;
        pos += (size_t)n;
    }
    int ok = pos == size && read(fd, block, 1) == 0;
    close(fd);
    return ok ? 1 : -1;
}

static int create_file(const char *path, const unsigned char *data, size_t size) {
    if (!roots_ok() || directory(APP_DIR) != 1 || directory(SYS_DIR) != 1) return -1;
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0644);
    if (fd < 0) { cs_media_trace("FILE_CREATE", errno); return -1; }
    size_t pos = 0;
    while (pos < size) {
        ssize_t n = write(fd, data+pos, size-pos);
        if (n <= 0) { cs_media_trace("FILE_WRITE", errno); break; }
        pos += (size_t)n;
    }
    if (close(fd) || pos != size || matches(path, data, size) != 1) {
        cs_media_trace("FILE_VERIFY", errno);
        remove(path);
        return -1;
    }
    return 0;
}

static int create_assets(int recorded) {
    if (!roots_ok()) return CS_MEDIA_CONFLICT;
    if (recorded && remove(RECORD)) return CS_MEDIA_MARKER;
    if (mkdir(APP_DIR, 0755)) { cs_media_trace("TITLE_CREATE", errno); return CS_MEDIA_CREATE; }
    if (directory(APP_DIR) != 1) return CS_MEDIA_CONFLICT;
    if (mkdir(SYS_DIR, 0755)) {
        cs_media_trace("SYS_CREATE", errno);
        remove(APP_DIR);
        return CS_MEDIA_CREATE;
    }
    if (create_file(ICON, cs_icon, sizeof cs_icon) == 0) {
        if (create_file(PARAM, cs_param, sizeof cs_param) == 0) return 0;
        remove(ICON);
    }
    remove(SYS_DIR);
    remove(APP_DIR);
    return CS_MEDIA_WRITE;
}

int cs_install_media(void) {
    static const unsigned char receipt[] = TITLE;
    cs_media_trace("OPEN_DIRECTORIES", 0);
    if (directory(USER_ROOT) != 1 || directory(APP_ROOT) != 1) return CS_MEDIA_APP_ROOT;
    if (directory(ROOT "data") != 1 || directory(STATE) != 1) return CS_MEDIA_STATE;
    cs_media_trace("CHECK_ASSETS", 0);
    int recorded = matches(RECORD, receipt, sizeof receipt);
    if (recorded < 0) return CS_MEDIA_MARKER;
    int exists = directory(APP_DIR);
    if (exists < 0) return CS_MEDIA_CONFLICT;
    int fresh = !exists;
    if (!fresh) {
        if (directory(SYS_DIR) != 1 || matches(PARAM, cs_param, sizeof cs_param) != 1 ||
            matches(ICON, cs_icon, sizeof cs_icon) != 1) return CS_MEDIA_CONFLICT;
        if (recorded) return CS_MEDIA_PRESENT;
    }
    struct Installer api = {0};
    int result = load_installer(&api);
    cs_media_trace("APP_RESOLVED", result);
    if (result) goto close_libs;
    cs_media_trace("INIT_BEGIN", 0);
    int rc = api.initialize();
    cs_media_trace("INIT_END", rc);
    if (rc) {
        result = CS_MEDIA_INIT;
        goto close_libs;
    }
    if (fresh) {
        cs_media_trace("ASSETS_BEGIN", 0);
        result = create_assets(recorded);
        cs_media_trace("ASSETS_END", result);
    }
    if (!result) {
        /* A rejected registration leaves verified assets available for retry. */
#ifdef CLOUDSAVE_MEDIA_RESCAN
        if (api.rescan) {
            cs_media_trace("RESCAN_BEGIN", 0);
            rc = api.rescan(NULL);
        } else
#endif
        {
            cs_media_trace("REGISTER_BEGIN", 0);
            rc = api.register_title(TITLE, ROOT "user/app/", NULL);
        }
        cs_media_trace("REGISTER_END", rc);
        if (rc) result = CS_MEDIA_REGISTER;
        else if (create_file(RECORD, receipt, sizeof receipt)) result = CS_MEDIA_MARKER;
    }
    cs_media_trace("TERM_BEGIN", 0);
    cs_media_trace("TERM_END", api.terminate());
close_libs:
    if (api.app) cs_media_trace("APP_CLOSE", dlclose(api.app));
    if (api.ipmi) cs_media_trace("IPMI_CLOSE", dlclose(api.ipmi));
    return result;
}
