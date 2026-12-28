/* Standalone installer. The CloudSave service runs independently. */
#include "media.h"
#include "media_trace.h"
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

struct Message { unsigned char reserved[45]; char text[3075]; };
extern int sceKernelSendNotificationRequest(int, struct Message *, size_t, int);

static int log_fd = -1;

static int prepare_log(void) {
    const char *log = "/data/CloudSave/media.log";
    struct stat st;
    if (mkdir("/data/CloudSave", 0700) && errno != EEXIST) return CS_MEDIA_STATE;
    if (lstat("/data/CloudSave", &st) || !S_ISDIR(st.st_mode)) return CS_MEDIA_STATE;
    int mode = O_WRONLY | O_APPEND | O_NOFOLLOW | O_NONBLOCK;
    if (lstat(log, &st) == 0) {
        if (!S_ISREG(st.st_mode) || st.st_nlink != 1) return CS_MEDIA_STATE;
    } else if (errno == ENOENT) mode |= O_CREAT | O_EXCL;
    else return CS_MEDIA_STATE;
    log_fd = open(log, mode, 0600);
    /* An unavailable log must not prevent a valid installation. */
    return 0;
}

static void append_record(const char *line, size_t len) {
    if (log_fd < 0) return;
    const int saved = errno;
    size_t pos = 0;
    while (pos < len) {
        ssize_t n = write(log_fd, line + pos, len - pos);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) {
            /* Never append a result to a broken or partial trace line. */
            close(log_fd);
            log_fd = -1;
            break;
        }
        pos += (size_t)n;
    }
    errno = saved;
}

void cs_media_trace(const char *stage, int code) {
    const int saved = errno;
    char line[128];
    int len = snprintf(line, sizeof line, "CloudSave Media | %.64s | %d\n", stage, code);
    if (len > 0 && (size_t)len < sizeof line) append_record(line, (size_t)len);
    errno = saved;
}

int main(void) {
#ifdef CLOUDSAVE_MEDIA_RESCAN
    static struct Message notice = {{0}, "CloudSave Media - Registro geral / App rescan"};
#else
    static struct Message notice = {{0}, "CloudSave Media - Iniciando / Starting"};
#endif
    int initial = sceKernelSendNotificationRequest(0, &notice, sizeof notice, 0);
    int result = prepare_log();
    cs_media_trace("MAIN", 0);
    cs_media_trace("NOTIFY_START", initial);
    if (!result) {
        cs_media_trace("INSTALL_BEGIN", 0);
        result = cs_install_media();
    }
    cs_media_trace("INSTALL_RESULT", result);
    if (result == CS_MEDIA_REGISTERED)
        snprintf(notice.text, sizeof notice.text, "CloudSave - Mídia / Media OK");
    else if (result == CS_MEDIA_PRESENT)
        snprintf(notice.text, sizeof notice.text, "CloudSave - Já instalado / Already installed");
    else
        snprintf(notice.text, sizeof notice.text, "CloudSave Media - Erro / Error %d", result);
    int final = sceKernelSendNotificationRequest(0, &notice, sizeof notice, 0);
    cs_media_trace("NOTIFY_RESULT", final);
    /* Only a complete final line represents an installer result. */
    char line[32];
    int len = snprintf(line, sizeof line, "RESULT %d\n", result);
    if (len > 0 && (size_t)len < sizeof line) append_record(line, (size_t)len);
    if (log_fd >= 0) close(log_fd);
    return result == CS_MEDIA_PRESENT ? 0 : result;
}
