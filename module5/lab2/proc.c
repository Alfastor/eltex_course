#include <linux/module.h>
#include <linux/init.h>
#include <linux/proc_fs.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/printk.h>
#include <linux/errno.h>
#include <linux/string.h>

#define PROC_NAME "lab2"
#define MAX_MSG_SIZE 4096
#define INITIAL_CAPACITY 16

static char *msg;
static size_t len;
static size_t capacity;

static struct proc_dir_entry *proc_entry;
static DEFINE_MUTEX(msg_lock);

static ssize_t read_proc(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    ssize_t ret;

    mutex_lock(&msg_lock);

    ret = simple_read_from_buffer(buf, count, ppos, msg, len);

    mutex_unlock(&msg_lock);

    return ret;
}

static ssize_t write_proc(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    size_t new_len;
    size_t required;
    size_t new_capacity;
    char *tmp;
    char *new_msg;

    if (count == 0)
        return 0;

    if (count > MAX_MSG_SIZE)
        return -ENOSPC;

    tmp = kmalloc(count, GFP_KERNEL);

    if (!tmp)
        return -ENOMEM;

    if (copy_from_user(tmp, buf, count)) {
        kfree(tmp);
        return -EFAULT;
    }

    mutex_lock(&msg_lock);

    if (count > MAX_MSG_SIZE - len) {
        mutex_unlock(&msg_lock);
        kfree(tmp);
        return -ENOSPC;
    }

    new_len = len + count;
    required = new_len + 1;

    if (required > capacity) {
        new_capacity = capacity;

        while (new_capacity < required) {
            if (new_capacity > (MAX_MSG_SIZE + 1) / 2) {
                new_capacity = MAX_MSG_SIZE + 1;
                break;
            }

            new_capacity *= 2;
        }

        new_msg = krealloc(msg, new_capacity, GFP_KERNEL);

        if (!new_msg) {
            mutex_unlock(&msg_lock);
            kfree(tmp);
            return -ENOMEM;
        }

        msg = new_msg;
        capacity = new_capacity;
    }

    memcpy(msg + len, tmp, count);

    len = new_len;
    msg[len] = '\0';
    *ppos = len;

    mutex_unlock(&msg_lock);

    kfree(tmp);

    return count;
}

static const struct proc_ops proc_fops = {
    .proc_read = read_proc,
    .proc_write = write_proc,
    .proc_lseek = NULL,
};

static int __init proc_init(void)
{
    msg = kzalloc(INITIAL_CAPACITY, GFP_KERNEL);

    if (!msg)
        return -ENOMEM;

    capacity = INITIAL_CAPACITY;
    len = 0;

    proc_entry = proc_create(PROC_NAME, 0644, NULL, &proc_fops);

    if (!proc_entry) {
        kfree(msg);
        msg = NULL;
        capacity = 0;
        return -ENOMEM;
    }

    pr_info("%s: loaded successfully\n", PROC_NAME);
    pr_info("%s: /proc/%s created\n", PROC_NAME, PROC_NAME);

    return 0;
}

static void __exit proc_cleanup(void)
{
    proc_remove(proc_entry);

    mutex_lock(&msg_lock);

    kfree(msg);
    msg = NULL;
    len = 0;
    capacity = 0;

    mutex_unlock(&msg_lock);

    pr_info("%s: unloaded successfully\n",PROC_NAME);
}

module_init(proc_init);
module_exit(proc_cleanup);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Alfastor");
MODULE_DESCRIPTION("proc filesystem interface");