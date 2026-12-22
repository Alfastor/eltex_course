#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/atomic.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/uaccess.h>

#define DEVICE_NAME "chardev"
#define BUFFER_SIZE 4096

struct chardev_data {
    dev_t devt;
    struct cdev cdev;
    struct class *chardev_class;
    struct device *chardev_device;
    struct mutex lock;
    atomic_t opened;
    char buffer[BUFFER_SIZE];
    size_t data_len;
};

static struct chardev_data chardev;

static int device_open(struct inode *inode, struct file *file)
{
    if (atomic_cmpxchg(&chardev.opened, 0, 1) != 0)
        return -EBUSY;

    file->private_data = &chardev;
    pr_info("device opened\n");
    return 0;
}

static int device_release(struct inode *inode, struct file *file)
{
    atomic_set(&chardev.opened, 0);
    pr_info("device closed\n");
    return 0;
}

static ssize_t device_read(struct file *file, char __user *user_buffer, size_t count, loff_t *offset)
{
    struct chardev_data *dev = file->private_data;
    size_t bytes_to_read;
    ssize_t ret;

    if (*offset < 0)
        return -EINVAL;

    if (mutex_lock_interruptible(&dev->lock))
        return -ERESTARTSYS;

    if ((size_t)*offset >= dev->data_len) {
        mutex_unlock(&dev->lock);
        return 0;
    }

    bytes_to_read = min_t(size_t, count, dev->data_len - (size_t)*offset);

    if (copy_to_user(user_buffer, dev->buffer + *offset, bytes_to_read)) {
        ret = -EFAULT;
    } else {
        *offset += bytes_to_read;
        ret = bytes_to_read;
    }

    mutex_unlock(&dev->lock);

    if (ret < 0)
        pr_err("failed to copy data to userspace: %zd\n", ret);
    else if (ret > 0)
        pr_info("sent %zd bytes to userspace\n", ret);

    return ret;
}

static ssize_t device_write(struct file *file, const char __user *user_buffer, size_t count, loff_t *offset)
{
    struct chardev_data *dev = file->private_data;
    char *temporary_buffer;
    ssize_t ret;

    if (count == 0)
        return 0;

    if (count > BUFFER_SIZE)
        return -EMSGSIZE;

    temporary_buffer = kmalloc(count, GFP_KERNEL);

    if (!temporary_buffer)
        return -ENOMEM;

    if (copy_from_user(temporary_buffer, user_buffer, count)) {
        kfree(temporary_buffer);
        return -EFAULT;
    }

    if (mutex_lock_interruptible(&dev->lock)) {
        kfree(temporary_buffer);
        return -ERESTARTSYS;
    }

    if (count > BUFFER_SIZE - dev->data_len) {
        mutex_unlock(&dev->lock);
        kfree(temporary_buffer);
        return -ENOSPC;
    }

    memcpy(dev->buffer + dev->data_len, temporary_buffer, count);
    dev->data_len += count;
    *offset = dev->data_len;

    mutex_unlock(&dev->lock);
    kfree(temporary_buffer);

    ret = count;
    pr_info("received %zd bytes from userspace\n", ret);
    return ret;
}

static const struct file_operations chardev_fops = {
    .owner = THIS_MODULE,
    .open = device_open,
    .release = device_release,
    .read = device_read,
    .write = device_write,
    .llseek = noop_llseek,
};

static int __init chardev_init(void)
{
    int ret;

    mutex_init(&chardev.lock);
    atomic_set(&chardev.opened, 0);
    chardev.data_len = 0;

    ret = alloc_chrdev_region(&chardev.devt, 0, 1, DEVICE_NAME);

    if (ret) {
        pr_err("failed to allocate device number: %d\n", ret);
        return ret;
    }

    cdev_init(&chardev.cdev, &chardev_fops);
    chardev.cdev.owner = THIS_MODULE;

    ret = cdev_add(&chardev.cdev, chardev.devt, 1);

    if (ret) {
        pr_err("failed to add character device: %d\n", ret);
        unregister_chrdev_region(chardev.devt, 1);
        return ret;
    }

    chardev.chardev_class = class_create(DEVICE_NAME);

    if (IS_ERR(chardev.chardev_class)) {
        ret = PTR_ERR(chardev.chardev_class);
        pr_err("failed to create device class: %d\n", ret);
        cdev_del(&chardev.cdev);
        unregister_chrdev_region(chardev.devt, 1);
        return ret;
    }

    chardev.chardev_device = device_create(chardev.chardev_class, NULL, chardev.devt, NULL, DEVICE_NAME);

    if (IS_ERR(chardev.chardev_device)) {
        ret = PTR_ERR(chardev.chardev_device);
        pr_err("failed to create device node: %d\n", ret);
        class_destroy(chardev.chardev_class);
        cdev_del(&chardev.cdev);
        unregister_chrdev_region(chardev.devt, 1);
        return ret;
    }

    pr_info("registered major=%u minor=%u\n", MAJOR(chardev.devt), MINOR(chardev.devt));
    pr_info("device created: /dev/%s\n", DEVICE_NAME);
    return 0;
}

static void __exit chardev_exit(void)
{
    device_destroy(chardev.chardev_class, chardev.devt);
    class_destroy(chardev.chardev_class);
    cdev_del(&chardev.cdev);
    unregister_chrdev_region(chardev.devt, 1);
    pr_info("character device removed\n");
}

module_init(chardev_init);
module_exit(chardev_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Alfastor");
MODULE_DESCRIPTION("Character device for data exchange between kernel and userspace");
