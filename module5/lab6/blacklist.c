#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/module.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/inet.h>
#include <linux/ip.h>
#include <linux/netfilter.h>
#include <linux/netfilter_ipv4.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/skbuff.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include <net/net_namespace.h>

#define PROC_NAME "blacklist"
#define MAX_BLACKLIST 64
#define MAX_COMMAND_LEN 32

static __be32 blocked_ips[MAX_BLACKLIST];
static unsigned int blocked_count;
static DEFINE_SPINLOCK(blacklist_lock);
static struct proc_dir_entry *blacklist_entry;

static bool is_ip_blocked(__be32 address)
{
    unsigned int i;
    bool found = false;

    spin_lock_bh(&blacklist_lock);

    for (i = 0; i < blocked_count; i++) {
        if (blocked_ips[i] == address) {
            found = true;
            break;
        }
    }

    spin_unlock_bh(&blacklist_lock);
    return found;
}

static unsigned int blacklist_hook(void *priv, struct sk_buff *skb, const struct nf_hook_state *state)
{
    struct iphdr *iph;
    __be32 destination;
    unsigned int header_length;

    if (!skb)
        return NF_ACCEPT;

    if (!pskb_may_pull(skb, sizeof(struct iphdr)))
        return NF_ACCEPT;

    iph = ip_hdr(skb);

    if (iph->version != 4 || iph->ihl < 5)
        return NF_ACCEPT;

    header_length = iph->ihl * 4;

    if (!pskb_may_pull(skb, header_length))
        return NF_ACCEPT;

    iph = ip_hdr(skb);
    destination = iph->daddr;

    if (is_ip_blocked(destination)) {
        pr_info_ratelimited("dropped outgoing packet to %pI4\n", &destination);
        return NF_DROP;
    }

    return NF_ACCEPT;
}

static struct nf_hook_ops blacklist_nf_hook = {
    .hook = blacklist_hook,
    .pf = NFPROTO_IPV4,
    .hooknum = NF_INET_LOCAL_OUT,
    .priority = NF_IP_PRI_FIRST,
};

static int blacklist_show(struct seq_file *seq, void *v)
{
    __be32 snapshot[MAX_BLACKLIST];
    unsigned int count;
    unsigned int i;

    spin_lock_bh(&blacklist_lock);
    count = blocked_count;
    memcpy(snapshot, blocked_ips, count * sizeof(snapshot[0]));
    spin_unlock_bh(&blacklist_lock);

    if (count == 0) {
        seq_puts(seq, "Blacklist is empty\n");
        return 0;
    }

    for (i = 0; i < count; i++)
        seq_printf(seq, "%pI4\n", &snapshot[i]);

    return 0;
}

static int blacklist_open(struct inode *inode, struct file *file)
{
    return single_open(file, blacklist_show, NULL);
}

static int parse_ipv4_address(const char *text, __be32 *address)
{
    if (!in4_pton(text, -1, (u8 *)address, -1, NULL))
        return -EINVAL;

    return 0;
}

static ssize_t blacklist_write(struct file *file, const char __user *user_buffer, size_t count, loff_t *offset)
{
    char command_buffer[MAX_COMMAND_LEN];
    char *cursor;
    char *operation;
    char *address_text;
    __be32 address;
    unsigned int i;
    int ret;

    if (count == 0)
        return 0;

    if (count >= sizeof(command_buffer))
        return -E2BIG;

    if (copy_from_user(command_buffer, user_buffer, count))
        return -EFAULT;

    command_buffer[count] = '\0';
    cursor = strim(command_buffer);
    operation = strsep(&cursor, " \t");

    if (!operation || !cursor)
        return -EINVAL;

    address_text = strim(cursor);

    if (!*address_text || strpbrk(address_text, " \t"))
        return -EINVAL;

    ret = parse_ipv4_address(address_text, &address);

    if (ret) {
        pr_warn("invalid IPv4 address: %s\n", address_text);
        return ret;
    }

    if (strcmp(operation, "add") == 0) {
        spin_lock_bh(&blacklist_lock);

        for (i = 0; i < blocked_count; i++) {
            if (blocked_ips[i] == address) {
                spin_unlock_bh(&blacklist_lock);
                return -EEXIST;
            }
        }

        if (blocked_count >= MAX_BLACKLIST) {
            spin_unlock_bh(&blacklist_lock);
            return -ENOSPC;
        }

        blocked_ips[blocked_count++] = address;
        spin_unlock_bh(&blacklist_lock);
        pr_info("added %pI4 to blacklist\n", &address);
        return count;
    }

    if (strcmp(operation, "del") == 0) {
        spin_lock_bh(&blacklist_lock);

        for (i = 0; i < blocked_count; i++) {
            if (blocked_ips[i] == address)
                break;
        }

        if (i == blocked_count) {
            spin_unlock_bh(&blacklist_lock);
            return -ENOENT;
        }

        if (i + 1 < blocked_count)
            memmove(&blocked_ips[i], &blocked_ips[i + 1], (blocked_count - i - 1) * sizeof(blocked_ips[0]));

        blocked_count--;
        spin_unlock_bh(&blacklist_lock);
        pr_info("removed %pI4 from blacklist\n", &address);
        return count;
    }

    return -EINVAL;
}

static const struct proc_ops blacklist_proc_ops = {
    .proc_open = blacklist_open,
    .proc_read = seq_read,
    .proc_write = blacklist_write,
    .proc_lseek = seq_lseek,
    .proc_release = single_release,
};

static int __init blacklist_init(void)
{
    int ret;

    blacklist_entry = proc_create(PROC_NAME, 0600, NULL, &blacklist_proc_ops);

    if (!blacklist_entry) {
        pr_err("failed to create /proc/%s\n", PROC_NAME);
        return -ENOMEM;
    }

    ret = nf_register_net_hook(&init_net, &blacklist_nf_hook);

    if (ret) {
        proc_remove(blacklist_entry);
        blacklist_entry = NULL;
        pr_err("failed to register IPv4 LOCAL_OUT hook: %d\n", ret);
        return ret;
    }

    pr_info("loaded; outgoing IPv4 filter active, control file /proc/%s\n", PROC_NAME);
    return 0;
}

static void __exit blacklist_exit(void)
{
    nf_unregister_net_hook(&init_net, &blacklist_nf_hook);
    proc_remove(blacklist_entry);
    blacklist_entry = NULL;
    pr_info("unloaded\n");
}

module_init(blacklist_init);
module_exit(blacklist_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Alfastor");
MODULE_DESCRIPTION("Outgoing netfilter blacklist");
