// SPDX-License-Identifier: GPL-2.0-only
/*
 * /dev/stpbt HCI transport for the MT6797 CONSYS persistent STP link.
 *
 * Userspace (Android Bluetooth HAL) speaks H4 over this node.  The owner
 * module owns WMT/STP and hands us decoded task-0 payloads in hard IRQ
 * context; we queue them and block readers until data is available.
 */

#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/poll.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/wait.h>
#include <linux/soc/mediatek/mt6797-bt.h>

#define STPBT_RING_SIZE	16384
#define STPBT_NAME	"stpbt"

struct stpbt {
	struct miscdevice misc;
	spinlock_t lock;		/* protects ring, head, tail, dead */
	wait_queue_head_t wait;
	u8 ring[STPBT_RING_SIZE];
	unsigned int head;
	unsigned int tail;
	bool dead;
	bool attached;
	struct mutex io_lock;		/* serializes read/write/open/close */
};

static struct stpbt stpbt;
static bool open_state;

static unsigned int stpbt_used(void)
{
	return stpbt.head - stpbt.tail;
}

static int stpbt_rx(void *context, const u8 *payload, unsigned int length)
{
	struct stpbt *s = context;
	unsigned long flags;
	unsigned int used;

	if (!length)
		return 0;
	spin_lock_irqsave(&s->lock, flags);
	used = stpbt_used();
	if (length > STPBT_RING_SIZE - used) {
		spin_unlock_irqrestore(&s->lock, flags);
		return 1;	/* refuse: peer retries */
	}
	while (length--) {
		s->ring[s->head++ % STPBT_RING_SIZE] = *payload++;
	}
	spin_unlock_irqrestore(&s->lock, flags);
	wake_up_interruptible(&s->wait);
	return 0;
}

static void stpbt_failed(void *context)
{
	struct stpbt *s = context;
	unsigned long flags;

	spin_lock_irqsave(&s->lock, flags);
	s->dead = true;
	spin_unlock_irqrestore(&s->lock, flags);
	wake_up_interruptible(&s->wait);
}

static const struct mt6797_bt_ops stpbt_ops = {
	.rx = stpbt_rx,
	.failed = stpbt_failed,
};

static int stpbt_open(struct inode *inode, struct file *file)
{
	int ret;

	mutex_lock(&stpbt.io_lock);
	if (open_state) {
		ret = -EBUSY;
		goto out;
	}
	spin_lock_irq(&stpbt.lock);
	stpbt.head = stpbt.tail = 0;
	stpbt.dead = false;
	spin_unlock_irq(&stpbt.lock);

	ret = mt6797_consys_bt_attach(&stpbt_ops, &stpbt);
	if (ret)
		goto out;
	stpbt.attached = true;
	open_state = true;
	pr_info("stpbt: HCI transport open\n");
out:
	mutex_unlock(&stpbt.io_lock);
	return ret;
}

static int stpbt_release(struct inode *inode, struct file *file)
{
	mutex_lock(&stpbt.io_lock);
	if (stpbt.attached) {
		mt6797_consys_bt_detach();
		stpbt.attached = false;
	}
	open_state = false;
	pr_info("stpbt: HCI transport closed\n");
	mutex_unlock(&stpbt.io_lock);
	return 0;
}

static ssize_t stpbt_read(struct file *file, char __user *buf, size_t count,
			  loff_t *pos)
{
	unsigned long flags;
	unsigned int n;
	u8 *tmp;
	int ret;

	if (!count)
		return 0;
	if (count > STPBT_RING_SIZE)
		count = STPBT_RING_SIZE;
	tmp = kmalloc(count, GFP_KERNEL);
	if (!tmp)
		return -ENOMEM;

	for (;;) {
		spin_lock_irqsave(&stpbt.lock, flags);
		if (stpbt.dead) {
			spin_unlock_irqrestore(&stpbt.lock, flags);
			ret = -ENODEV;
			goto out;
		}
		n = stpbt_used();
		if (n) {
			if (n > count)
				n = count;
			for (unsigned int i = 0; i < n; i++)
				tmp[i] = stpbt.ring[(stpbt.tail + i) %
						    STPBT_RING_SIZE];
			stpbt.tail += n;
			spin_unlock_irqrestore(&stpbt.lock, flags);
			break;
		}
		spin_unlock_irqrestore(&stpbt.lock, flags);
		if (file->f_flags & O_NONBLOCK) {
			ret = -EAGAIN;
			goto out;
		}
		if (wait_event_interruptible(stpbt.wait,
					     stpbt_used() || stpbt.dead)) {
			ret = -ERESTARTSYS;
			goto out;
		}
	}
	if (copy_to_user(buf, tmp, n)) {
		ret = -EFAULT;
		goto out;
	}
	ret = n;
out:
	kfree(tmp);
	return ret;
}

static ssize_t stpbt_write(struct file *file, const char __user *buf,
			   size_t count, loff_t *pos)
{
	u8 *tmp;
	int ret;

	if (!count)
		return 0;
	if (count > 4096)
		count = 4096;
	tmp = memdup_user(buf, count);
	if (IS_ERR(tmp))
		return PTR_ERR(tmp);
	ret = mt6797_consys_bt_send(tmp, count);
	kfree(tmp);
	return ret ? ret : count;
}

static __poll_t stpbt_poll(struct file *file, poll_table *wait)
{
	__poll_t mask = EPOLLOUT | EPOLLWRNORM;

	poll_wait(file, &stpbt.wait, wait);
	spin_lock_irq(&stpbt.lock);
	if (stpbt_used() || stpbt.dead)
		mask |= EPOLLIN | EPOLLRDNORM;
	spin_unlock_irq(&stpbt.lock);
	return mask;
}

static const struct file_operations stpbt_fops = {
	.owner = THIS_MODULE,
	.open = stpbt_open,
	.release = stpbt_release,
	.read = stpbt_read,
	.write = stpbt_write,
	.poll = stpbt_poll,
	.llseek = no_llseek,
};

static int __init stpbt_init(void)
{
	spin_lock_init(&stpbt.lock);
	init_waitqueue_head(&stpbt.wait);
	mutex_init(&stpbt.io_lock);
	stpbt.misc.minor = MISC_DYNAMIC_MINOR;
	stpbt.misc.name = STPBT_NAME;
	stpbt.misc.fops = &stpbt_fops;
	stpbt.misc.mode = 0666;
	return misc_register(&stpbt.misc);
}
module_init(stpbt_init);

static void __exit stpbt_exit(void)
{
	misc_deregister(&stpbt.misc);
}
module_exit(stpbt_exit);

MODULE_DESCRIPTION("MT6797 CONSYS /dev/stpbt HCI transport");
MODULE_LICENSE("GPL");
