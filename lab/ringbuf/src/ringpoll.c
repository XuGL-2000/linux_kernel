/*
 * ringpoll.c -- 验证 /dev/ringbuf 的阻塞、非阻塞与 poll() 语义
 *
 * 覆盖四个场景：
 *   1. 空缓冲 + O_NONBLOCK 读        -> -EAGAIN
 *   2. 阻塞读                        -> 被 write 唤醒
 *   3. 空缓冲 poll(POLLIN)           -> 超时
 *   4. 满缓冲 + O_NONBLOCK 写        -> -EAGAIN；读走一部分后 poll(POLLOUT) 就绪
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <stdint.h>

#include "ringbuf_ioctl.h"

#define DEV   "/dev/" DEVICE_NAME
#define CHUNK (256 * 1024)

static int fails;

static void ok(int cond, const char *what)
{
    printf("  [%s] %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond)
        fails++;
}

static int open_dev(int flags, const char *what)
{
    int fd = open(DEV, flags);
    if (fd < 0) {
        printf("  [FAIL] open %s (O_%s): %s\n", DEV, what, strerror(errno));
        fails++;
    }
    return fd;
}

/* 1) 空 + O_NONBLOCK 读 */
static void test_nonblock_empty(void)
{
    int fd = open_dev(O_RDWR | O_NONBLOCK, "RDWR|NONBLOCK");
    char b[16];
    ssize_t n;

    if (fd < 0)
        return;
    ioctl(fd, RBUF_CLEAR);

    errno = 0;
    n = read(fd, b, sizeof(b));
    ok(n == -1 && errno == EAGAIN, "空缓冲 + O_NONBLOCK read() 返回 -EAGAIN");

    close(fd);
}

/* 2) 阻塞读被写唤醒 */
static void test_blocking_read(void)
{
    int wfd = open_dev(O_RDWR, "RDWR");
    pid_t pid;
    int st = 0;

    if (wfd < 0)
        return;
    ioctl(wfd, RBUF_CLEAR);

    pid = fork();
    if (pid == 0) {
        int fd = open(DEV, O_RDONLY);   /* 阻塞模式 */
        char buf[64] = {0};
        ssize_t n;

        if (fd < 0)
            _exit(2);
        n = read(fd, buf, sizeof(buf) - 1);      /* 应该睡在这里 */
        printf("    子进程: 阻塞 read 返回 %zd 字节 '%s'\n", n, buf);
        _exit(n == 7 ? 0 : 1);
    }

    usleep(400000);                              /* 让子进程先睡下 */
    if (write(wfd, "wakeup!", 7) != 7)
        printf("    父进程写入失败: %s\n", strerror(errno));

    waitpid(pid, &st, 0);
    ok(WIFEXITED(st) && WEXITSTATUS(st) == 0, "阻塞 read 被 write 唤醒并拿到数据");

    close(wfd);
}

/* 3) 空缓冲 poll 超时 */
static void test_poll_timeout(void)
{
    int fd = open_dev(O_RDWR, "RDWR");
    struct pollfd p;
    int r;

    if (fd < 0)
        return;
    ioctl(fd, RBUF_CLEAR);

    p.fd = fd;
    p.events = POLLIN;
    p.revents = 0;
    r = poll(&p, 1, 300);
    ok(r == 0, "空缓冲 poll(POLLIN, 300ms) 超时返回 0");

    close(fd);
}

/* 4) poll 被写入唤醒 */
static void test_poll_wakeup(void)
{
    int wfd = open_dev(O_RDWR, "RDWR");
    pid_t pid;
    int st = 0;

    if (wfd < 0)
        return;
    ioctl(wfd, RBUF_CLEAR);

    pid = fork();
    if (pid == 0) {
        int fd = open(DEV, O_RDONLY);
        struct pollfd p = { 0 };
        int r;

        if (fd < 0)
            _exit(2);
        p.fd = fd;
        p.events = POLLIN;
        r = poll(&p, 1, 3000);                   /* 应该睡到父进程写数据 */
        printf("    子进程: poll 返回 %d, revents=0x%x\n", r, p.revents);
        _exit((r == 1 && (p.revents & POLLIN)) ? 0 : 1);
    }

    usleep(400000);
    if (write(wfd, "x", 1) != 1)
        printf("    父进程写入失败: %s\n", strerror(errno));

    waitpid(pid, &st, 0);
    ok(WIFEXITED(st) && WEXITSTATUS(st) == 0, "poll(POLLIN) 被写入唤醒");

    close(wfd);
}

/* 5) 满缓冲的写语义 + POLLOUT */
static void test_full_buffer(void)
{
    int fd = open_dev(O_RDWR | O_NONBLOCK, "RDWR|NONBLOCK");
    int cap = 0;
    char *buf;
    struct pollfd p;
    ssize_t n;
    int r;

    if (fd < 0)
        return;
    if (ioctl(fd, RBUF_GETSIZE, &cap) < 0 || cap <= 0) {
        printf("  [FAIL] ioctl GETSIZE\n");
        fails++;
        close(fd);
        return;
    }
    ioctl(fd, RBUF_CLEAR);

    buf = malloc(cap);
    if (!buf) {
        printf("  [FAIL] malloc\n");
        fails++;
        close(fd);
        return;
    }
    memset(buf, 0xAB, cap);

    n = write(fd, buf, cap);                     /* 填满 */
    ok(n == cap, "写满整个缓冲区");

    errno = 0;
    n = write(fd, buf, 1);
    ok(n == -1 && errno == EAGAIN, "满缓冲 + O_NONBLOCK write() 返回 -EAGAIN");

    p.fd = fd;
    p.events = POLLOUT;
    p.revents = 0;
    r = poll(&p, 1, 100);
    ok(r == 0, "满缓冲 poll(POLLOUT, 100ms) 超时");

    n = read(fd, buf, CHUNK);                    /* 读走一部分，腾空间 */
    ok(n == CHUNK, "读走 256KB");

    p.revents = 0;
    r = poll(&p, 1, 100);
    ok(r == 1 && (p.revents & POLLOUT), "腾出空间后 poll(POLLOUT) 立即就绪");

    free(buf);
    close(fd);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("[ringpoll] 设备: %s\n", DEV);
    test_nonblock_empty();
    test_blocking_read();
    test_poll_timeout();
    test_poll_wakeup();
    test_full_buffer();

    printf("[ringpoll] 结束，失败项: %d\n", fails);
    return fails ? 1 : 0;
}
