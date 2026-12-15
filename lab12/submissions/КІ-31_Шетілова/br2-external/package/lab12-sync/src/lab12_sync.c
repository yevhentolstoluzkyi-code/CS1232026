// SPDX-License-Identifier: GPL-2.0-only
/*
 * lab12_sync — потоки ядра, черга робіт і синхронізація: стенд ЛР 12.
 *
 * Модуль нічого не робить сам. Експерименти запускаються записом у
 * /proc/lab12_sync, а результат останнього читається звідти ж:
 *
 *   echo "count РЕЖИМ ПОТОКИ ІТЕРАЦІЇ" > /proc/lab12_sync
 *       ПОТОКИ потоків ядра, кожен прив'язаний до свого процесора,
 *       ІТЕРАЦІЇ разів збільшують спільний лічильник. РЕЖИМ — чим
 *       захищено збільшення: none | atomic | spin | mutex | percpu.
 *       Результат: скільки збільшень мало бути, скільки є і скільки
 *       наносекунд коштує одне збільшення.
 *
 *   echo "cfg РЕЖИМ ЧИТАЧІ МС" > /proc/lab12_sync
 *       ЧИТАЧІ потоків протягом МС мілісекунд читають «конфігурацію» —
 *       вісім слів, які завжди мають бути рівні номеру версії. Тим часом
 *       робота в черзі робіт (delayed_work) раз на тік оновлює
 *       конфігурацію. РЕЖИМ — чим захищено читання й оновлення:
 *       none | spin | rw | rcu. Результат: скільки прочитано, скільки з
 *       прочитаного було «розірваною» версією, скільки було оновлень і
 *       скільки наносекунд коштує одне читання.
 *
 *   cat /proc/lab12_sync
 *
 * Експерименти виконуються по одному: запис чекає, доки закінчиться
 * попередній (м'ютекс run_lock).
 */
#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/atomic.h>
#include <linux/completion.h>
#include <linux/cpumask.h>
#include <linux/delay.h>
#include <linux/jiffies.h>
#include <linux/kthread.h>
#include <linux/ktime.h>
#include <linux/math64.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/mutex.h>
#include <linux/percpu.h>
#include <linux/proc_fs.h>
#include <linux/rcupdate.h>
#include <linux/sched.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/workqueue.h>

#define MAX_THREADS	16
#define CFG_WORDS	8

static unsigned int max_iters = 10000000;
module_param(max_iters, uint, 0644);
MODULE_PARM_DESC(max_iters, "upper limit for ITERS in the count experiment");

enum mode { M_NONE, M_ATOMIC, M_SPIN, M_MUTEX, M_PERCPU, M_RW, M_RCU };
static const char *const mode_names[] = {
	[M_NONE] = "none", [M_ATOMIC] = "atomic", [M_SPIN] = "spin",
	[M_MUTEX] = "mutex", [M_PERCPU] = "percpu", [M_RW] = "rw", [M_RCU] = "rcu",
};

/* Один експеримент за раз; під цим же м'ютексом — текст результату. */
static DEFINE_MUTEX(run_lock);
static char result[256] = "no experiment yet\n";

/* ───────────────────── спільне для потоків експерименту ───────────────────── */

struct run;

/* Аргумент кожного потоку: спільний стан і власний номер. */
struct worker_arg {
	struct run *r;
	unsigned int id;
};

struct run {
	enum mode mode;
	unsigned int nthreads;
	unsigned long iters;		/* count: ітерацій на потік */
	unsigned long end;		/* cfg: до якого jiffies читати */
	atomic_t running;		/* скільки потоків ще працюють */
	struct completion done;		/* останній потік, що закінчив, сигналить */
	struct task_struct *task[MAX_THREADS];
	struct worker_arg arg[MAX_THREADS];
	unsigned long reads[MAX_THREADS];	/* cfg: прочитано кожним читачем */
	unsigned long bad[MAX_THREADS];		/* cfg: з них розірваних */
};

/*
 * Кінець роботи потоку. Потік не повертається з функції одразу: інакше
 * його task_struct може зникнути раніше, ніж kthread_stop() до нього
 * дістанеться. Він повідомляє «я закінчив» і спить, доки його не зупинять.
 */
static int worker_finish(struct run *r)
{
	/* Хто закінчив останнім, будить того, хто чекає в run_threads(). */
	if (atomic_dec_and_test(&r->running))
		complete(&r->done);

	/* Далі чекаємо на kthread_stop(). Стан ставимо ДО перевірки прапорця:
 * тоді пробудження, що прийде між перевіркою і schedule(), не
 * загубиться. */
	for (;;) {
		set_current_state(TASK_INTERRUPTIBLE);
		if (kthread_should_stop())
			break;
		schedule();
	}
	__set_current_state(TASK_RUNNING);
	return 0;
}

/* Зупинити перші n потоків прогону. */
static void stop_threads(struct run *r, unsigned int n)
{
	while (n--)
		kthread_stop(r->task[n]);
}

/* Наступний онлайн-процесор по колу. */
static int next_online_cpu(int cpu)
{
	cpu = cpumask_next(cpu, cpu_online_mask);
	return cpu < nr_cpu_ids ? cpu : cpumask_first(cpu_online_mask);
}

/*
 * Запустити nthreads потоків fn, кожен на своєму процесорі (по колу),
 * дочекатися, доки всі закінчать, і зупинити їх. Повертає тривалість у нс
 * від пробудження першого потоку до завершення останнього або помилку.
 */
static s64 run_threads(struct run *r, int (*fn)(void *), const char *tag)
{
	int cpu = cpumask_first(cpu_online_mask);
	unsigned int i;
	u64 t0, t1;

	atomic_set(&r->running, r->nthreads);
	init_completion(&r->done);

	for (i = 0; i < r->nthreads; i++) {
		struct task_struct *t;

		r->arg[i].r = r;
		r->arg[i].id = i;
		t = kthread_create(fn, &r->arg[i], "lab12/%s%u", tag, i);
		if (IS_ERR(t)) {
			s64 err = PTR_ERR(t);

			stop_threads(r, i);
			return err;
		}
		kthread_bind(t, cpu);
		r->task[i] = t;
		cpu = next_online_cpu(cpu);
	}

	t0 = ktime_get_ns();
	for (i = 0; i < r->nthreads; i++)
		wake_up_process(r->task[i]);
	wait_for_completion(&r->done);
	t1 = ktime_get_ns();

	for (i = 0; i < r->nthreads; i++)
		kthread_stop(r->task[i]);
	return t1 - t0;
}

/* ───────────────────────── експеримент count ───────────────────────── */

static unsigned long plain_counter;		/* none, spin, mutex */
static atomic64_t atomic_counter;		/* atomic */
static DEFINE_PER_CPU(unsigned long, pcpu_counter);	/* percpu */
static DEFINE_SPINLOCK(count_lock);
static DEFINE_MUTEX(count_mutex);

/* Одне збільшення лічильника в режимі mode. */
static __always_inline void count_once(enum mode mode)
{
	switch (mode) {
	case M_NONE:
		/* Три кроки без захисту: прочитати, додати, записати. */
		WRITE_ONCE(plain_counter, READ_ONCE(plain_counter) + 1);
		break;
	case M_ATOMIC:
		atomic64_inc(&atomic_counter);
		break;
	case M_SPIN:
		spin_lock(&count_lock);
		plain_counter++;
		spin_unlock(&count_lock);
		break;
	case M_MUTEX:
		mutex_lock(&count_mutex);
		plain_counter++;
		mutex_unlock(&count_mutex);
		break;
	case M_PERCPU:
		this_cpu_inc(pcpu_counter);
		break;
	default:
		break;
	}
}

static int count_worker(void *data)
{
	struct worker_arg *a = data;
	struct run *r = a->r;
	enum mode mode = r->mode;
	unsigned long i;

	for (i = 0; i < r->iters; i++) {
		count_once(mode);
		/* Довгий цикл у ядрі має час від часу віддавати процесор. */
		if ((i & 1023) == 1023)
			cond_resched();
	}
	return worker_finish(r);
}

static unsigned long count_total(enum mode mode)
{
	unsigned long sum = 0;
	int cpu;

	switch (mode) {
	case M_ATOMIC:
		return atomic64_read(&atomic_counter);
	case M_PERCPU:
		/* Сума копій усіх процесорів: на момент читання вона наближена. */
		for_each_possible_cpu(cpu)
		sum += per_cpu(pcpu_counter, cpu);
		return sum;
	default:
		return READ_ONCE(plain_counter);
	}
}

static int run_count(struct run *r)
{
	unsigned long expected, got;
	s64 ns;
	int cpu;

	plain_counter = 0;
	atomic64_set(&atomic_counter, 0);
	for_each_possible_cpu(cpu)
		per_cpu(pcpu_counter, cpu) = 0;

	ns = run_threads(r, count_worker, "c");
	if (ns < 0)
		return ns;

	expected = r->iters * r->nthreads;
	got = count_total(r->mode);
	/* ns_per_inc: скільки в середньому коштує одне збільшення з погляду
	 * одного потоку (стіна / ітерацій). Без конкуренції він не залежить
	 * від кількості потоків. */
	snprintf(result, sizeof(result),
		 "count mode=%s threads=%u iters=%lu expected=%lu got=%lu lost=%lu ns=%lld ns_per_inc=%llu.%01llu\n",
		 mode_names[r->mode], r->nthreads, r->iters, expected, got,
		 expected - got, ns,
		 div64_u64(ns, r->iters),
		 div64_u64((u64)ns * 10, r->iters) % 10);
	pr_info("%s", result);
	return 0;
}

/* ────────────────────────── експеримент cfg ────────────────────────── */

struct lab12_cfg {
	unsigned long gen;
	unsigned long v[CFG_WORDS];	/* завжди мають дорівнювати gen */
	struct rcu_head rcu;
};

static struct lab12_cfg cfg_inplace;		/* none, spin, rw: оновлюється на місці */
static DEFINE_SPINLOCK(cfg_spin);
static DEFINE_RWLOCK(cfg_rw);
static struct lab12_cfg __rcu *cfg_rcu;		/* rcu: замінюється цілком */
static DEFINE_MUTEX(cfg_update_lock);		/* rcu: один оновлювач за раз */

static enum mode cfg_mode;
static bool writer_on;
static unsigned long updates;

static void cfg_writer_fn(struct work_struct *work);
static DECLARE_DELAYED_WORK(cfg_writer, cfg_writer_fn);

static void fill_inplace(unsigned long gen)
{
	int i;

	WRITE_ONCE(cfg_inplace.gen, gen);
	for (i = 0; i < CFG_WORDS; i++)
		WRITE_ONCE(cfg_inplace.v[i], gen);
}

/* RCU-оновлення: нова версія замість зміни на місці. false — не вистачило пам'яті. */

/* Не нуль, якщо слова версії не збігаються з її номером («розірвана» версія). */
static __always_inline unsigned long cfg_diff(const struct lab12_cfg *c)
{
	unsigned long gen = c->gen, diff = 0;
	int i;

	for (i = 0; i < CFG_WORDS; i++)
		diff |= c->v[i] ^ gen;
	return diff;
}

/*
 * Робота в черзі робіт: виконується в контексті процесу (потік kworker),
 * тож тут можна спати і виділяти пам'ять з GFP_KERNEL.
 */
static void cfg_writer_fn(struct work_struct *work)
{
	unsigned long gen = updates + 1;
	bool done = true;

	switch (cfg_mode) {
	case M_NONE:
		fill_inplace(gen);
		break;
	case M_SPIN:
		spin_lock(&cfg_spin);
		fill_inplace(gen);
		spin_unlock(&cfg_spin);
		break;
	case M_RW:
		write_lock(&cfg_rw);
		fill_inplace(gen);
		write_unlock(&cfg_rw);
		break;
	case M_RCU: {
		struct lab12_cfg *fresh, *prev;
		int i;

		fresh = kmalloc(sizeof(*fresh), GFP_KERNEL);
		if (!fresh) {
			done = false;
			break;
		}
		fresh->gen = gen;
		for (i = 0; i < CFG_WORDS; i++)
			fresh->v[i] = gen;

		mutex_lock(&cfg_update_lock);
		prev = rcu_replace_pointer(cfg_rcu, fresh,
					   lockdep_is_held(&cfg_update_lock));
		mutex_unlock(&cfg_update_lock);

		/* Стару версію ще можуть читати: звільнить її ядро після grace period. */
		kfree_rcu(prev, rcu);
		break;
	}
	default:
		break;
	}
	if (done)
		updates = gen;

	/* Поки експеримент іде, ставимо цю саму роботу в чергу ще раз. */
	if (READ_ONCE(writer_on))
		schedule_delayed_work(&cfg_writer, 1);
}

/* Прочитати конфігурацію: 0 — узгоджена версія, 1 — розірвана. */
static __always_inline int read_cfg(enum mode mode)
{
	unsigned long diff;
	int i;

	switch (mode) {
	case M_NONE: {
			unsigned long gen = READ_ONCE(cfg_inplace.gen);

			diff = 0;
			for (i = 0; i < CFG_WORDS; i++)
				diff |= READ_ONCE(cfg_inplace.v[i]) ^ gen;
			break;
		}
	case M_SPIN:
		spin_lock(&cfg_spin);
		diff = cfg_diff(&cfg_inplace);
		spin_unlock(&cfg_spin);
		break;
	case M_RW:
		read_lock(&cfg_rw);
		diff = cfg_diff(&cfg_inplace);
		read_unlock(&cfg_rw);
		break;
	case M_RCU:
		rcu_read_lock();
		diff = cfg_diff(rcu_dereference(cfg_rcu));
		rcu_read_unlock();
		break;
	default:
		diff = 0;
		break;
	}
	return diff != 0;
}

static int cfg_reader(void *data)
{
	struct worker_arg *a = data;
	struct run *r = a->r;
	enum mode mode = r->mode;
	unsigned long reads = 0, bad = 0;

	while (time_before(jiffies, r->end)) {
		int i;

		for (i = 0; i < 1024; i++)
			bad += read_cfg(mode);
		reads += 1024;
		cond_resched();
	}
	r->reads[a->id] = reads;
	r->bad[a->id] = bad;
	return worker_finish(r);
}

static int run_cfg(struct run *r, unsigned int ms)
{
	unsigned long reads = 0, bad = 0;
	unsigned int i;
	s64 ns;

	cfg_mode = r->mode;
	updates = 0;
	fill_inplace(0);
	memset(r->reads, 0, sizeof(r->reads));
	memset(r->bad, 0, sizeof(r->bad));

	WRITE_ONCE(writer_on, true);
	schedule_delayed_work(&cfg_writer, 1);
	r->end = jiffies + msecs_to_jiffies(ms);
	ns = run_threads(r, cfg_reader, "r");
	WRITE_ONCE(writer_on, false);
	cancel_delayed_work_sync(&cfg_writer);
	if (ns < 0)
		return ns;

	for (i = 0; i < r->nthreads; i++) {
		reads += r->reads[i];
		bad += r->bad[i];
	}
	/* ns_per_read: скільки в середньому коштує одне читання з погляду
	 * одного читача (стіна × читачів / усіх читань). */
	reads = max(reads, 1UL);
	snprintf(result, sizeof(result),
		 "cfg mode=%s readers=%u ms=%u reads=%lu bad=%lu updates=%lu ns_per_read=%llu.%01llu\n",
		 mode_names[r->mode], r->nthreads, ms, reads, bad, updates,
		 div64_u64((u64)ns * r->nthreads, reads),
		 div64_u64((u64)ns * r->nthreads * 10, reads) % 10);
	pr_info("%s", result);
	return 0;
}

/* ─────────────────────────── /proc/lab12_sync ─────────────────────────── */

static int parse_mode(const char *s, bool cfg)
{
	int m;

	for (m = 0; m < ARRAY_SIZE(mode_names); m++) {
		if (strcmp(s, mode_names[m]))
			continue;
		if (cfg && (m == M_NONE || m == M_SPIN || m == M_RW || m == M_RCU))
			return m;
		if (!cfg && m <= M_PERCPU)
			return m;
	}
	return -EINVAL;
}

static ssize_t sync_write(struct file *file, const char __user *ubuf,
			  size_t len, loff_t *ppos)
{
	char buf[64], cmd[8], mode[8];
	unsigned int n, arg;
	struct run *r;
	int m, err;

	if (len >= sizeof(buf))
		return -EINVAL;
	if (copy_from_user(buf, ubuf, len))
		return -EFAULT;
	buf[len] = '\0';
	if (sscanf(buf, "%7s %7s %u %u", cmd, mode, &n, &arg) != 4)
		return -EINVAL;
	if (n < 1 || n > MAX_THREADS)
		return -EINVAL;

	r = kzalloc(sizeof(*r), GFP_KERNEL);
	if (!r)
		return -ENOMEM;
	/* Чекаємо попередній експеримент; Ctrl-C перериває очікування. */
	err = mutex_lock_interruptible(&run_lock);
	if (err)
		goto out_free;

	r->nthreads = n;
	if (!strcmp(cmd, "count") && (m = parse_mode(mode, false)) >= 0 &&
	    arg >= 1 && arg <= max_iters) {
		r->mode = m;
		r->iters = arg;
		err = run_count(r);
	} else if (!strcmp(cmd, "cfg") && (m = parse_mode(mode, true)) >= 0 &&
		   arg >= 10 && arg <= 60000) {
		r->mode = m;
		err = run_cfg(r, arg);
	} else {
		err = -EINVAL;
	}
	mutex_unlock(&run_lock);
out_free:
	kfree(r);
	return err ? err : len;
}

static int sync_show(struct seq_file *m, void *v)
{
	mutex_lock(&run_lock);
	seq_puts(m, result);
	mutex_unlock(&run_lock);
	return 0;
}

static int sync_open(struct inode *inode, struct file *file)
{
	return single_open(file, sync_show, NULL);
}

static const struct proc_ops sync_ops = {
	.proc_open	= sync_open,
	.proc_read	= seq_read,
	.proc_lseek	= seq_lseek,
	.proc_release	= single_release,
	.proc_write	= sync_write,
};

static struct proc_dir_entry *proc_entry;

static int __init lab12_sync_init(void)
{
	struct lab12_cfg *c;

	c = kzalloc(sizeof(*c), GFP_KERNEL);
	if (!c)
		return -ENOMEM;
	RCU_INIT_POINTER(cfg_rcu, c);

	proc_entry = proc_create("lab12_sync", 0600, NULL, &sync_ops);
	if (!proc_entry) {
		kfree(c);
		return -ENOMEM;
	}
	pr_info("ready: %u CPUs online, write commands to /proc/lab12_sync\n",
		num_online_cpus());
	return 0;
}

static void __exit lab12_sync_exit(void)
{
	/* 1. Нових команд більше не буде: proc_remove чекає й на ті записи,
	 *    що саме виконуються. */
	proc_remove(proc_entry);
	/* 2. Робота з черги не має пережити модуль: її код зникне. */
	cancel_delayed_work_sync(&cfg_writer);
	/* 3. Читачів уже немає — пільгового періоду чекати не треба. Старі
	 *    версії, віддані kfree_rcu, ядро звільнить саме: код модуля для
	 *    цього не потрібен. */
	kfree(rcu_dereference_protected(cfg_rcu, 1));
	pr_info("unloaded\n");
}

module_init(lab12_sync_init);
module_exit(lab12_sync_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("LAB12 student");
MODULE_DESCRIPTION("LAB12: kernel threads, a workqueue and five ways to share data");
