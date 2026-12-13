#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <sys/ioctl.h>

#include "chardev_ioctl.h"   /* 与驱动共用同一份 DEVICE_NAME / ioctl 号 */

#define DEVICE_PATH "/dev/" DEVICE_NAME

int main(void)
{
    int fd = open(DEVICE_PATH, O_RDWR);
    if (fd < 0) {
        perror("open /dev/hello");
        return 1;
    }
    printf("[user] opened %s (fd=%d)\n", DEVICE_PATH, fd);

    const char *msg = "hello from userspace!";
    ssize_t n = write(fd, msg, strlen(msg));
    printf("[user] write '%s' -> %zd bytes\n", msg, n);

    char buf[128];
    memset(buf, 0, sizeof(buf));
    off_t r = lseek(fd, 0, SEEK_SET);   /* 读写共享文件位置，读前拨回开头 */
    printf("[user] lseek -> %lld\n", (long long)r);
    n = read(fd, buf, sizeof(buf) - 1);
    printf("[user] read -> %zd bytes: '%s'\n", n, buf);

    int size = -1;
    if (ioctl(fd, HELLO_IOCTL_GETSIZE, &size) == 0)
        printf("[user] ioctl GETSIZE -> %d\n", size);
    else
        perror("[user] ioctl GETSIZE");

    if (ioctl(fd, HELLO_IOCTL_CLEAR) == 0)
        printf("[user] ioctl CLEAR ok\n");
    else
        perror("[user] ioctl CLEAR");

    memset(buf, 0, sizeof(buf));
    n = read(fd, buf, sizeof(buf) - 1);
    printf("[user] read after clear -> %zd bytes\n", n);

    close(fd);
    printf("[user] closed\n");
    return 0;
}
