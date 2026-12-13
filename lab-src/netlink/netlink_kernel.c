#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <net/sock.h>
#include <linux/netlink.h>
#include <linux/skbuff.h>
#include <linux/timer.h>
#include <linux/string.h>
#include <linux/sched.h>
#include <linux/nsproxy.h>

#define NETLINK_TEST 31   /* 自定义 netlink 协议号（0-31，31 用于实验） */

static struct sock *nl_sk = NULL;
static struct timer_list notify_timer;
static u32 user_pid;       /* 记录订阅的用户态进程 pid，0 表示还没人订阅 */

/* 内核 -> 用户态：单播一条消息给已订阅的进程 */
static void nl_send_to_user(const char *msg)
{
    struct sk_buff *skb;
    struct nlmsghdr *nlh;
    int msg_size = strlen(msg) + 1;
    int res;

    if (user_pid == 0)
        return;   /* 还没有用户态进程订阅，直接忽略 */

    skb = nlmsg_new(msg_size, GFP_ATOMIC);
    if (!skb) {
        pr_err("nl: nlmsg_new failed\n");
        return;
    }

    nlh = nlmsg_put(skb, 0, 0, NLMSG_DONE, msg_size, 0);
    strcpy(nlmsg_data(nlh), msg);

    res = nlmsg_unicast(nl_sk, skb, user_pid);
    if (res < 0)
        pr_err("nl: nlmsg_unicast failed: %d\n", res);
}

/* 定时器回调：周期性向用户态推送 */
static void notify_timer_cb(struct timer_list *t)
{
    nl_send_to_user("kernel notify: periodic push");
    mod_timer(&notify_timer, jiffies + 2 * HZ);   /* 每 2 秒推送一次 */
}

/* 用户态 -> 内核：netlink 收到消息的回调 */
static void nl_recv_msg(struct sk_buff *skb)
{
    struct nlmsghdr *nlh = nlmsg_hdr(skb);
    int payload_len = nlh->nlmsg_len - NLMSG_HDRLEN;
    char *data = (char *)nlmsg_data(nlh);

    pr_info("nl: received %d bytes from pid %d: '%s'\n",
            payload_len, nlh->nlmsg_pid, data);

    /* 记录订阅者 pid，后续推送都发给它 */
    user_pid = nlh->nlmsg_pid;

    /* 立刻回复一条单播消息 */
    nl_send_to_user("hello from kernel: message received");
}

static int __init nl_init(void)
{
    struct netlink_kernel_cfg cfg = {
        .input = nl_recv_msg,
    };

    nl_sk = netlink_kernel_create(current->nsproxy->net_ns, NETLINK_TEST, &cfg);
    if (!nl_sk) {
        pr_err("nl: netlink_kernel_create failed\n");
        return -ENOMEM;
    }

    timer_setup(&notify_timer, notify_timer_cb, 0);
    mod_timer(&notify_timer, jiffies + 2 * HZ);

    pr_info("nl: netlink module loaded (protocol=%d)\n", NETLINK_TEST);
    return 0;
}

static void __exit nl_exit(void)
{
    del_timer_sync(&notify_timer);
    if (nl_sk)
        netlink_kernel_release(nl_sk);
    pr_info("nl: netlink module unloaded\n");
}

module_init(nl_init);
module_exit(nl_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Ayran");
MODULE_DESCRIPTION("Netlink demo: kernel<->userspace");
