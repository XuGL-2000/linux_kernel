#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <stdint.h>
#include <errno.h>

#include "ringbuf_ioctl.h"   /* 与驱动共用同一份 DEVICE_NAME / RBUF_* 命令号 */

#define DEV   "/dev/" DEVICE_NAME
#define CHUNK (64 * 1024)          /* 64KB 块 */
#define TOTAL (8 * 1024 * 1024)    /* 写入 8MB，远超 4MB 容量，强制多次环绕 */

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    int fd = open(DEV, O_RDWR | O_NONBLOCK);   /* 单线程自己生产自己消费，不能阻塞 */
    if (fd < 0) {
        perror("open /dev/ringbuf");
        return 1;
    }

    int cap = -1;
    ioctl(fd, RBUF_GETSIZE, &cap);
    printf("[user] ring capacity = %d bytes (%d MB)\n", cap, cap / (1024 * 1024));

    /* 1) 简单往返 */
    const char *msg = "hello ring buffer";
    ssize_t w = write(fd, msg, strlen(msg));
    if (w != (ssize_t)strlen(msg)) {
        perror("[user] write");
        return 1;
    }
    char small[64] = {0};
    int n = read(fd, small, sizeof(small) - 1);
    printf("[user] roundtrip: '%s' (%d bytes)\n", small, n);

    /* 2) 大数据环绕测试：写 8MB 递增字节序列，边写边读校验 */
    uint8_t *wbuf = malloc(CHUNK);
    uint8_t *rbuf = malloc(CHUNK);
    uint32_t seq = 0;       /* 下一个要写入的字节值 */
    uint32_t expect = 0;    /* 下一个期望读到的字节值 */
    size_t written = 0, read_total = 0;

    while (written < TOTAL) {
        size_t i;
        for (i = 0; i < CHUNK; i++)
            wbuf[i] = (uint8_t)((seq + i) & 0xFF);

        ssize_t wn = write(fd, wbuf, CHUNK);
        if (wn > 0) {
            seq += wn;
            written += wn;
            continue;
        }
        if (wn < 0 && errno != EAGAIN) {
            perror("write");
            return 1;
        }
        /* 写不进去（O_NONBLOCK 下是 -EAGAIN）：读出一段腾空间 */
        ssize_t rn = read(fd, rbuf, CHUNK);
        if (rn < 0 && errno != EAGAIN) {
            perror("read");
            return 1;
        }
        if (rn <= 0)
            continue;
        for (i = 0; i < (size_t)rn; i++) {
            if (rbuf[i] != (uint8_t)(expect & 0xFF)) {
                printf("[user] MISMATCH at byte %zu: got %u, expected %u\n",
                       read_total + i, rbuf[i], (unsigned)(expect & 0xFF));
                return 1;
            }
            expect++;
        }
        read_total += rn;
    }

    /* 3) 排空剩余数据并校验 */
    for (;;) {
        ssize_t rn = read(fd, rbuf, CHUNK);
        if (rn < 0) {
            if (errno == EAGAIN)
                break;                  /* 读空了 */
            perror("read");
            return 1;
        }
        if (rn == 0)
            break;
        size_t i;
        for (i = 0; i < (size_t)rn; i++) {
            if (rbuf[i] != (uint8_t)(expect & 0xFF)) {
                printf("[user] MISMATCH at byte %zu (drain)\n", read_total + i);
                return 1;
            }
            expect++;
        }
        read_total += rn;
    }

    printf("[user] written=%zu read=%zu bytes, VERIFY OK (data intact across wrap)\n",
           written, read_total);

    free(wbuf);
    free(rbuf);
    close(fd);
    return 0;
}
