// SPDX-License-Identifier: GPL-2.0
/*
 * lab13_ring — драйвер символьного пристрою для ЛР 13.
 *
 * Модуль створює ndevs пристроїв /dev/lab13-0, /dev/lab13-1, ... з одним
 * старшим номером і різними молодшими. Кожен пристрій — кільцевий буфер
 * у пам'яті ядра: що один процес записав, те інший прочитає, як із каналу
 * (pipe). Порожній буфер присипляє читача, повний — письменника;
 * O_NONBLOCK замість сну повертає -EAGAIN; poll/select/epoll знають, коли
 * можна читати й писати; ioctl очищає буфер, віддає статистику і змінює
 * розмір. У sysfs — атрибути /sys/class/lab13/lab13-N/{used,size}.
 *
 *   insmod lab13_ring.ko [ndevs=2] [bufsize=4096]
 */
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/poll.h>
#include <linux/sched/signal.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

#include "lab13_ioctl.h"

#define LAB13_NAME	"lab13"
#define LAB13_MAXDEVS	4
#define LAB13_MINBUF	16
#define LAB13_MAXBUF	(1 << 20)

static int ndevs = 2;
module_param(ndevs, int, 0444);
MODULE_PARM_DESC(ndevs, "скільки пристроїв /dev/lab13-N створити (1..4)");

static unsigned int bufsize = 4096;
module_param(bufsize, uint, 0444);
MODULE_PARM_DESC(bufsize, "початковий розмір кільцевого буфера в байтах (16..1048576)");

/*
 * Стан одного пристрою. Усе, крім cdev і dev, захищає lock: його беруть
 * read, write, poll, ioctl і атрибути sysfs. Це м'ютекс, а не
 * спін-блокування, бо під ним викликаємо copy_to_user/copy_from_user, а
 * вони можуть заснути на сторінковому збої (Лекція 13).
 */
struct lab13_dev {
	struct cdev cdev;		/* зв'язок «номер пристрою → file_operations» */
	struct device *dev;		/* вузол у моделі пристроїв: sysfs і /dev */
	struct mutex lock;
	wait_queue_head_t readq;	/* тут сплять читачі, коли буфер порожній */
	wait_queue_head_t writeq;	/* тут сплять письменники, коли буфер повний */
	char *buf;			/* кільцевий буфер */
	size_t size;			/* його розмір */
	size_t head;			/* куди писати наступний байт */
	size_t tail;			/* звідки читати наступний байт */
	size_t used;			/* скільки байтів у буфері */
	struct lab13_stats st;		/* лічильники для LAB13_IOC_GET_STATS */
};

static dev_t lab13_devt;		/* перший номер: старший + молодший 0 */
static struct lab13_dev *lab13_devs;	/* масив з ndevs пристроїв */

/* ───────────────────────── кільцевий буфер (готово) ───────────────────────── */

/* Скільки байтів можна прочитати одним шматком, не перетинаючи кінця масиву. */
static size_t ring_read_span(const struct lab13_dev *d)
{
	return min(d->used, d->size - d->tail);
}

/* Скільки байтів можна записати одним шматком, не перетинаючи кінця масиву. */
static size_t ring_write_span(const struct lab13_dev *d)
{
	return min(d->size - d->used, d->size - d->head);
}

/* n байтів від tail прочитано: зсунути tail. */
static void ring_consume(struct lab13_dev *d, size_t n)
{
	d->tail = (d->tail + n) % d->size;
	d->used -= n;
}

/* n байтів від head записано: зсунути head. */
static void ring_produce(struct lab13_dev *d, size_t n)
{
	d->head = (d->head + n) % d->size;
	d->used += n;
}

/* ───────────────────────── відкриття і закриття ───────────────────────── */

static int lab13_open(struct inode *inode, struct file *f)
{
	struct lab13_dev *d;

	d = container_of(inode->i_cdev, struct lab13_dev, cdev);
	f->private_data = d;

	mutex_lock(&d->lock);
	d->st.opens++;
	mutex_unlock(&d->lock);

	/* Позиції у файлі немає: пристрій — потік байтів, як канал. */
	return stream_open(inode, f);
}

static int lab13_release(struct inode *inode, struct file *f)
{
	struct lab13_dev *d = f->private_data;

	mutex_lock(&d->lock);
	d->st.opens--;
	mutex_unlock(&d->lock);
	return 0;
}

/* ───────────────────────── читання і запис ───────────────────────── */

static ssize_t lab13_read(struct file *f, char __user *ubuf, size_t count, loff_t *ppos)
{
	struct lab13_dev *d = f->private_data;
	size_t got = 0;

	if (count == 0)
		return 0;

	if (mutex_lock_interruptible(&d->lock))
		return -ERESTARTSYS;

	/* Порожній буфер: або EAGAIN, або сон, причому без м'ютекса. */
	while (d->used == 0) {
		bool nonblock = f->f_flags & O_NONBLOCK;

		if (!nonblock)
			d->st.reads_blocked++;
		mutex_unlock(&d->lock);
		if (nonblock)
			return -EAGAIN;
		if (wait_event_interruptible(d->readq, READ_ONCE(d->used) > 0))
			return -ERESTARTSYS;
		/* Прокинулись без м'ютекса: дані міг забрати інший читач. */
		if (mutex_lock_interruptible(&d->lock))
			return -ERESTARTSYS;
	}

	/* Кільце може "перегортатися" через кінець масиву: беремо шматками. */
	do {
		size_t n = min(count - got, ring_read_span(d));
		size_t miss = copy_to_user(ubuf + got, d->buf + d->tail, n);

		ring_consume(d, n - miss);
		got += n - miss;
		if (miss)
			break;
	} while (got < count && d->used > 0);

	d->st.bytes_read += got;
	mutex_unlock(&d->lock);

	if (got == 0)
		return -EFAULT;
	wake_up_interruptible(&d->writeq);
	return got;
}

static ssize_t lab13_write(struct file *f, const char __user *ubuf, size_t count,
						   loff_t *ppos)
{
	struct lab13_dev *d = f->private_data;
	size_t put = 0;

	if (count == 0)
		return 0;

	if (mutex_lock_interruptible(&d->lock))
		return -ERESTARTSYS;

	/* Повний буфер: або EAGAIN, або сон на writeq без м'ютекса. */
	while (d->used == d->size) {
		bool nonblock = f->f_flags & O_NONBLOCK;

		if (!nonblock)
			d->st.writes_blocked++;
		mutex_unlock(&d->lock);
		if (nonblock)
			return -EAGAIN;
		if (wait_event_interruptible(d->writeq,
									 READ_ONCE(d->used) < READ_ONCE(d->size)))
			return -ERESTARTSYS;
		if (mutex_lock_interruptible(&d->lock))
			return -ERESTARTSYS;
	}

	do {
		size_t n = min(count - put, ring_write_span(d));
		size_t miss = copy_from_user(d->buf + d->head, ubuf + put, n);

		ring_produce(d, n - miss);
		put += n - miss;
		if (miss)
			break;
	} while (put < count && d->used < d->size);

	d->st.bytes_written += put;
	mutex_unlock(&d->lock);

	if (put == 0)
		return -EFAULT;
	wake_up_interruptible(&d->readq);
	return put;
}

/* ───────────────────────── poll ───────────────────────── */

static __poll_t lab13_poll(struct file *f, poll_table *pt)
{
	struct lab13_dev *d = f->private_data;
	__poll_t mask = 0;

	/* Лише реєстрація черг: poll_wait сам нікого не присипляє. */
	poll_wait(f, &d->readq, pt);
	poll_wait(f, &d->writeq, pt);

	mutex_lock(&d->lock);
	if (d->used > 0)
		mask |= EPOLLIN | EPOLLRDNORM;
	if (d->used < d->size)
		mask |= EPOLLOUT | EPOLLWRNORM;
	mutex_unlock(&d->lock);

	return mask;
}

/* ───────────────────────── ioctl ───────────────────────── */

static long lab13_ioctl(struct file *f, unsigned int cmd, unsigned long arg)
{
	struct lab13_dev *d = f->private_data;
	void __user *uarg = (void __user *)arg;

	switch (cmd) {
	case LAB13_IOC_CLEAR:
		mutex_lock(&d->lock);
		d->head = d->tail = d->used = 0;
		mutex_unlock(&d->lock);
		wake_up_interruptible(&d->writeq);
		return 0;

	case LAB13_IOC_GET_STATS: {
		struct lab13_stats snap;

		/* Знімок робимо під м'ютексом, а віддаємо користувачу вже без нього. */
		mutex_lock(&d->lock);
		snap = d->st;
		snap.used = d->used;
		snap.size = d->size;
		snap.minor = MINOR(d->cdev.dev);
		mutex_unlock(&d->lock);

		if (copy_to_user(uarg, &snap, sizeof(snap)))
			return -EFAULT;
		return 0;
	}

	case LAB13_IOC_RESIZE: {
		char *fresh, *prev = NULL;
		long ret = 0;
		u32 want;

		if (get_user(want, (u32 __user *)uarg))
			return -EFAULT;
		if (want < LAB13_MINBUF || want > LAB13_MAXBUF)
			return -EINVAL;

		/* kmalloc(GFP_KERNEL) може спати, тому виділяємо до м'ютекса. */
		fresh = kmalloc(want, GFP_KERNEL);
		if (!fresh)
			return -ENOMEM;

		mutex_lock(&d->lock);
		if (d->used) {
			ret = -EBUSY;
		} else {
			prev = d->buf;
			d->buf = fresh;
			d->size = want;
			d->head = d->tail = 0;
		}
		mutex_unlock(&d->lock);

		/* Зайвий буфер (новий при EBUSY, старий після підміни) — поза м'ютексом. */
		kfree(ret ? fresh : prev);
		if (!ret)
			wake_up_interruptible(&d->writeq);
		return ret;
	}

	default:
		return -ENOTTY; /* «не та команда для цього пристрою» */
	}
}

static const struct file_operations lab13_fops = {
	.owner		= THIS_MODULE,
	.open		= lab13_open,
	.release	= lab13_release,
	.read		= lab13_read,
	.write		= lab13_write,
	.poll		= lab13_poll,
	.unlocked_ioctl	= lab13_ioctl,
};

/* ───────────────────────── модель пристроїв і sysfs (готово) ───────────────────────── */

static ssize_t used_show(struct device *dev, struct device_attribute *attr, char *out)
{
	struct lab13_dev *d = dev_get_drvdata(dev);
	size_t used;

	mutex_lock(&d->lock);
	used = d->used;
	mutex_unlock(&d->lock);
	return sysfs_emit(out, "%zu\n", used);
}
static DEVICE_ATTR_RO(used);

static ssize_t size_show(struct device *dev, struct device_attribute *attr, char *out)
{
	struct lab13_dev *d = dev_get_drvdata(dev);
	size_t size;

	mutex_lock(&d->lock);
	size = d->size;
	mutex_unlock(&d->lock);
	return sysfs_emit(out, "%zu\n", size);
}
static DEVICE_ATTR_RO(size);

static struct attribute *lab13_attrs[] = {
	&dev_attr_used.attr,
	&dev_attr_size.attr,
	NULL,
};
ATTRIBUTE_GROUPS(lab13);

/* Права вузла в /dev: читати й писати можуть усі (як /dev/null). */
static char *lab13_devnode(const struct device *dev, umode_t *mode)
{
	if (mode)
		*mode = 0666;
	return NULL;
}

static const struct class lab13_class = {
	.name		= LAB13_NAME,
	.dev_groups	= lab13_groups,
	.devnode	= lab13_devnode,
};

/* ───────────────────────── реєстрація ───────────────────────── */

/* Підготувати пристрій номер i і зробити його видимим. */
static int lab13_dev_setup(struct lab13_dev *d, int i)
{
	dev_t devt = MKDEV(MAJOR(lab13_devt), i);
	int err;

	/* Усе, що читають open/read/write, готуємо ДО cdev_add. */
	d->buf = kmalloc(bufsize, GFP_KERNEL);
	if (!d->buf)
		return -ENOMEM;
	d->size = bufsize;
	mutex_init(&d->lock);
	init_waitqueue_head(&d->readq);
	init_waitqueue_head(&d->writeq);

	cdev_init(&d->cdev, &lab13_fops);
	d->cdev.owner = THIS_MODULE;
	err = cdev_add(&d->cdev, devt, 1);
	if (err)
		goto drop_buf;

	d->dev = device_create(&lab13_class, NULL, devt, d, LAB13_NAME "-%d", i);
	if (IS_ERR(d->dev)) {
		err = PTR_ERR(d->dev);
		goto drop_cdev;
	}
	return 0;

drop_cdev:
	cdev_del(&d->cdev);
drop_buf:
	kfree(d->buf);
	return err;
}

/* Прибрати пристрій — у порядку, зворотному до lab13_dev_setup (готово). */
static void lab13_dev_teardown(struct lab13_dev *d)
{
	device_destroy(&lab13_class, d->cdev.dev);
	cdev_del(&d->cdev);
	kfree(d->buf);
}

static int __init lab13_init(void)
{
	int err, i;

	if (ndevs < 1 || ndevs > LAB13_MAXDEVS || bufsize < LAB13_MINBUF ||
		bufsize > LAB13_MAXBUF)
		return -EINVAL;

	err = alloc_chrdev_region(&lab13_devt, 0, ndevs, LAB13_NAME);
	if (err)
		return err;

	err = class_register(&lab13_class);
	if (err)
		goto undo_region;

	lab13_devs = kcalloc(ndevs, sizeof(*lab13_devs), GFP_KERNEL);
	if (!lab13_devs) {
		err = -ENOMEM;
		goto undo_class;
	}

	for (i = 0; i < ndevs; i++) {
		err = lab13_dev_setup(&lab13_devs[i], i);
		if (err)
			goto undo_devs;
	}

	pr_info("lab13_ring: major=%d ndevs=%d bufsize=%u\n",
			MAJOR(lab13_devt), ndevs, bufsize);
	return 0;

undo_devs:
	while (i-- > 0)
		lab13_dev_teardown(&lab13_devs[i]);
	kfree(lab13_devs);
undo_class:
	class_unregister(&lab13_class);
undo_region:
	unregister_chrdev_region(lab13_devt, ndevs);
	return err;
}

static void __exit lab13_exit(void)
{
	int i;

	for (i = ndevs - 1; i >= 0; i--)
		lab13_dev_teardown(&lab13_devs[i]);
	kfree(lab13_devs);
	class_unregister(&lab13_class);
	unregister_chrdev_region(lab13_devt, ndevs);
	pr_info("lab13_ring: unloaded\n");
}

module_init(lab13_init);
module_exit(lab13_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("SPZ course, specialty 123");
MODULE_DESCRIPTION("LAB13: ring-buffer character device");
