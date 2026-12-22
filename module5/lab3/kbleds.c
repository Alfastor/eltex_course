#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/module.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/kstrtox.h>
#include <linux/tty.h>
#include <linux/tty_driver.h>
#include <linux/vt.h>
#include <linux/vt_kern.h>
#include <linux/console.h>
#include <linux/console_struct.h>
#include <linux/kd.h>
#include <linux/timer.h>
#include <linux/jiffies.h>
#include <linux/workqueue.h>
#include <linux/mutex.h>
#include <linux/atomic.h>

#define SYSFS_DIR "kbleds"
#define SYSFS_ATTR "led_mask"
#define BLINK_INTERVAL_MS 500
#define LED_MASK_MAX 0x07
#define LED_RESTORE 0xFF

static struct kobject *kbleds_kobject;
static struct timer_list blink_timer;
static struct work_struct led_work;
static DEFINE_MUTEX(control_lock);

static unsigned int led_mask;
static atomic_t blink_phase = ATOMIC_INIT(1);
static bool timer_enabled;

static int apply_keyboard_leds(unsigned int value)
{
    struct vc_data *vc;
    struct tty_struct *tty;
    int ret;

    console_lock();

    if (fg_console < 0 || fg_console >= MAX_NR_CONSOLES) {
        ret = -ENODEV;
    } else {
        vc = vc_cons[fg_console].d;

        if (!vc || !vc->port.tty) {
            ret = -ENODEV;
        } else {
            tty = vc->port.tty;

            if (!tty->ops || !tty->ops->ioctl) {
                ret = -EOPNOTSUPP;
            } else {
                ret = tty->ops->ioctl(tty, KDSETLED, value);

                if (ret == -ENOIOCTLCMD)
                    ret = -ENOTTY;
            }
        }
    }

    console_unlock();
    return ret;
}

static void led_work_func(struct work_struct *work)
{
    unsigned int mask;
    unsigned int value;
    int ret;

    if (!READ_ONCE(timer_enabled))
        return;

    mask = READ_ONCE(led_mask) & LED_MASK_MAX;
    value = atomic_read(&blink_phase) ? mask : 0;
    ret = apply_keyboard_leds(value);

    if (ret)
        pr_err_ratelimited("KDSETLED failed: %d\n", ret);
}

static void blink_timer_func(struct timer_list *timer)
{
    if (!READ_ONCE(timer_enabled))
        return;

    atomic_xor(1, &blink_phase);
    schedule_work(&led_work);

    if (READ_ONCE(timer_enabled))
        mod_timer(&blink_timer, jiffies + msecs_to_jiffies(BLINK_INTERVAL_MS));
}

static ssize_t led_mask_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
    return sysfs_emit(buf, "%u\n", READ_ONCE(led_mask));
}

static ssize_t led_mask_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
    unsigned int new_mask;
    int ret;

    ret = kstrtouint(buf, 10, &new_mask);

    if (ret) {
        pr_warn("invalid LED mask format\n");
        return ret;
    }

    if (new_mask > LED_MASK_MAX) {
        pr_warn("LED mask %u is outside the allowed range 0..7\n", new_mask);
        return -ERANGE;
    }

    mutex_lock(&control_lock);

    WRITE_ONCE(timer_enabled, false);
    timer_delete_sync(&blink_timer);
    cancel_work_sync(&led_work);

    ret = apply_keyboard_leds(new_mask);

    if (ret) {
        WRITE_ONCE(led_mask, 0);
        atomic_set(&blink_phase, 0);

        if (apply_keyboard_leds(LED_RESTORE))
            pr_warn("could not restore the normal LED mode after an ioctl error\n");

        mutex_unlock(&control_lock);
        pr_err("failed to apply LED mask %u: %d\n", new_mask, ret);
        return ret;
    }

    WRITE_ONCE(led_mask, new_mask);

    if (new_mask) {
        atomic_set(&blink_phase, 1);
        WRITE_ONCE(timer_enabled, true);
        mod_timer(&blink_timer, jiffies + msecs_to_jiffies(BLINK_INTERVAL_MS));
    } else {
        atomic_set(&blink_phase, 0);
    }

    mutex_unlock(&control_lock);

    pr_info("LED mask set to %u\n", new_mask);
    return count;
}

static struct kobj_attribute led_mask_attribute = __ATTR(led_mask, 0644, led_mask_show, led_mask_store);

static int __init kbleds_init(void)
{
    int ret;

    timer_setup(&blink_timer, blink_timer_func, 0);
    INIT_WORK(&led_work, led_work_func);

    kbleds_kobject = kobject_create_and_add(SYSFS_DIR, kernel_kobj);

    if (!kbleds_kobject) {
        pr_err("failed to create the sysfs object\n");
        return -ENOMEM;
    }

    ret = sysfs_create_file(kbleds_kobject, &led_mask_attribute.attr);

    if (ret) {
        pr_err("failed to create the sysfs attribute: %d\n", ret);
        kobject_put(kbleds_kobject);
        kbleds_kobject = NULL;
        return ret;
    }

    WRITE_ONCE(led_mask, 0);
    WRITE_ONCE(timer_enabled, false);
    atomic_set(&blink_phase, 0);

    pr_info("loaded; control file is /sys/kernel/%s/%s\n", SYSFS_DIR, SYSFS_ATTR);
    return 0;
}

static void __exit kbleds_exit(void)
{
    sysfs_remove_file(kbleds_kobject, &led_mask_attribute.attr);

    mutex_lock(&control_lock);
    WRITE_ONCE(timer_enabled, false);
    timer_shutdown_sync(&blink_timer);
    cancel_work_sync(&led_work);
    WRITE_ONCE(led_mask, 0);
    atomic_set(&blink_phase, 0);

    if (apply_keyboard_leds(LED_RESTORE))
        pr_warn("could not restore the normal keyboard LED mode\n");
    else
        pr_info("normal keyboard LED mode restored\n");

    mutex_unlock(&control_lock);

    kobject_put(kbleds_kobject);
    kbleds_kobject = NULL;

    pr_info("unloaded\n");
}

module_init(kbleds_init);
module_exit(kbleds_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Alfastor");
MODULE_DESCRIPTION("Keyboard LED blinking controlled through sysfs");
