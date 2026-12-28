/* Register only the CloudSave browser tile. No executable or token on disk. */
#include "media.h"
#include "media_assets.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int sceAppInstUtilInitialize(void);
int sceAppInstUtilAppInstallTitleDir(const char *, const char *, void *);
int sceAppInstUtilTerminate(void);

#define TITLE "CSAV07079"
#define RECEIPT "media-" TITLE ".ok"
#ifdef CLOUDSAVE_MEDIA_TEST
#define ROOT ""
#else
#define ROOT "/"
#endif

static int directory(int parent, const char *name) {
    return openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW, 0);
}

/* 1 = identical, 0 = absent, -1 = mismatch or unsafe file. */
static int matches(int dir, const char *name, const unsigned char *data, size_t size) {
    int fd = openat(dir, name, O_RDONLY | O_NONBLOCK | O_NOFOLLOW, 0);
    if (fd < 0) return errno == ENOENT ? 0 : -1;
    struct stat st;
    int ok = !fstat(fd, &st) && S_ISREG(st.st_mode) && (size_t)st.st_size == size;
    unsigned char block[1024];
    while (ok && size) {
        ssize_t n = read(fd, block, size < sizeof block ? size : sizeof block);
        if (n <= 0 || memcmp(data, block, (size_t)n)) {
            ok = 0;
            break;
        }
        data += n;
        size -= (size_t)n;
    }
    close(fd);
    return ok ? 1 : -1;
}

static int create_file(int dir, const char *name, const unsigned char *data, size_t size) {
    int fd = openat(dir, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0644);
    if (fd < 0) return -1;
    size_t pos = 0;
    while (pos < size) {
        ssize_t n = write(fd, data + pos, size - pos);
        if (n <= 0) break;
        pos += (size_t)n;
    }
    if (close(fd) || pos != size || matches(dir, name, data, size) != 1) {
        unlinkat(dir, name, 0);
        return -1;
    }
    return 0;
}

static int prepare_assets(int title, int fresh) {
    if (fresh && mkdirat(title, "sce_sys", 0755)) return CS_MEDIA_CREATE;
    int sys = directory(title, "sce_sys");
    if (sys < 0) return fresh ? CS_MEDIA_CREATE : CS_MEDIA_CONFLICT;
    int result = 0;
    if (!fresh) {
        if (matches(sys, "param.json", cs_param, sizeof cs_param) != 1 ||
            matches(sys, "icon0.png", cs_icon, sizeof cs_icon) != 1)
            result = CS_MEDIA_CONFLICT;
    } else if (create_file(sys, "icon0.png", cs_icon, sizeof cs_icon)) {
        result = CS_MEDIA_WRITE;
    } else if (create_file(sys, "param.json", cs_param, sizeof cs_param)) {
        unlinkat(sys, "icon0.png", 0);
        result = CS_MEDIA_WRITE;
    }
    close(sys);
    if (fresh && result) unlinkat(title, "sce_sys", AT_REMOVEDIR);
    return result;
}

static int install(int apps, int state) {
    static const unsigned char receipt[] = TITLE;
    int recorded = matches(state, RECEIPT, receipt, sizeof receipt);
    if (recorded < 0) return CS_MEDIA_MARKER;
    int title = directory(apps, TITLE);
    int fresh = title < 0;
    if (fresh) {
        if (errno != ENOENT) return CS_MEDIA_CONFLICT;
        /* The user may have deleted the tile in the console's UI. */
        if (recorded && unlinkat(state, RECEIPT, 0)) return CS_MEDIA_MARKER;
        if (mkdirat(apps, TITLE, 0755)) return CS_MEDIA_CREATE;
        title = directory(apps, TITLE);
        if (title < 0) return CS_MEDIA_CREATE;
    }
    int result = prepare_assets(title, fresh);
    close(title);
    if (result) {
        if (fresh) unlinkat(apps, TITLE, AT_REMOVEDIR);
        return result;
    }
    if (!fresh && recorded) return CS_MEDIA_PRESENT;

    /* A failed registration leaves the verified assets available for retry. */
    if (sceAppInstUtilInitialize()) return CS_MEDIA_INIT;
    int status = sceAppInstUtilAppInstallTitleDir(TITLE, ROOT "user/app/", NULL);
    sceAppInstUtilTerminate();
    if (status) return CS_MEDIA_REGISTER;
    if (create_file(state, RECEIPT, receipt, sizeof receipt)) return CS_MEDIA_MARKER;
    return CS_MEDIA_REGISTERED;
}

int cs_install_media(void) {
    int user = directory(AT_FDCWD, ROOT "user");
    if (user < 0) return CS_MEDIA_APP_ROOT;
    int apps = directory(user, "app");
    close(user);
    if (apps < 0) return CS_MEDIA_APP_ROOT;
    int data = directory(AT_FDCWD, ROOT "data");
    int state = data < 0 ? -1 : directory(data, "CloudSave");
    if (data >= 0) close(data);
    int result = state < 0 ? CS_MEDIA_STATE : install(apps, state);
    if (state >= 0) close(state);
    close(apps);
    return result;
}
