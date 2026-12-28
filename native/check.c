/* Optional startup check, with no network, file access or background service. */
#include <stddef.h>

struct Message { unsigned char reserved[45]; char text[3075]; };
extern int sceKernelSendNotificationRequest(int, struct Message *, size_t, int);

int main(void) {
    static struct Message notice = {{0}, "CloudSave Check 4 OK"};
    return sceKernelSendNotificationRequest(0, &notice, sizeof notice, 0);
}
