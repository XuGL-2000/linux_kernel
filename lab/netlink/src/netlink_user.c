#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <linux/netlink.h>

#include "netlink_proto.h"   /* NETLINK_TEST / MAX_PAYLOAD，与内核侧共用 */

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);   /* 无缓冲，便于实时看到输出 */
    int fd;
    struct sockaddr_nl src_addr, dst_addr;
    struct nlmsghdr *nlh;
    char msg[] = "hello from userspace";

    /* 1. 创建 netlink socket */
    fd = socket(AF_NETLINK, SOCK_RAW, NETLINK_TEST);
    if (fd < 0) {
        perror("socket");
        return 1;
    }

    /* 2. 绑定：用自己的 pid 作为端口号 */
    memset(&src_addr, 0, sizeof(src_addr));
    src_addr.nl_family = AF_NETLINK;
    src_addr.nl_pid = getpid();
    src_addr.nl_groups = 0;
    if (bind(fd, (struct sockaddr *)&src_addr, sizeof(src_addr)) < 0) {
        perror("bind");
        return 1;
    }

    /* 3. 目标地址：pid=0 表示发给内核 */
    memset(&dst_addr, 0, sizeof(dst_addr));
    dst_addr.nl_family = AF_NETLINK;
    dst_addr.nl_pid = 0;
    dst_addr.nl_groups = 0;

    /* 4. 构造 netlink 消息发给内核 */
    nlh = malloc(NLMSG_SPACE(strlen(msg) + 1));
    nlh->nlmsg_len = NLMSG_LENGTH(strlen(msg) + 1);
    nlh->nlmsg_pid = getpid();
    nlh->nlmsg_flags = 0;
    strcpy(NLMSG_DATA(nlh), msg);

    printf("[user] send to kernel: '%s'\n", msg);
    sendto(fd, nlh, nlh->nlmsg_len, 0,
           (struct sockaddr *)&dst_addr, sizeof(dst_addr));

    /* 5. 循环接收：1 条回复 + 若干条周期推送，共收 3 条后退出 */
    for (int i = 0; i < 3; i++) {
        char buf[MAX_PAYLOAD];
        struct sockaddr_nl nladdr;
        socklen_t addrlen = sizeof(nladdr);
        int len = recvfrom(fd, buf, sizeof(buf), 0,
                           (struct sockaddr *)&nladdr, &addrlen);
        if (len < 0) {
            perror("recvfrom");
            break;
        }
        struct nlmsghdr *r_nlh = (struct nlmsghdr *)buf;
        printf("[user] recv from kernel: '%s'\n", (char *)NLMSG_DATA(r_nlh));
    }

    free(nlh);
    close(fd);
    return 0;
}
