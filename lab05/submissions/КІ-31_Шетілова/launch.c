/* launch — запуск програми в контрольованому оточенні (ЛР 5, частина 2–3).
 *
 *   launch [-e ІМ'Я=ЗНАЧЕННЯ]... [-u ІМ'Я]... [-C КАТАЛОГ] [-o ФАЙЛ]
 *          [-l ЖУРНАЛ] [-d [-p PIDФАЙЛ]] [--] ПРОГРАМА [АРГ...]
 *
 * Специфікація — у lab05/README.md. Завдання позначено TODO 2 і TODO 3.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAXENV 64

/* Що дитина повідомляє батькові через канал звіту */
enum stage { ST_PID = 1, ST_CHDIR, ST_OPEN, ST_EXEC };
struct report { int stage; int value; };   /* value: PID або errno */

struct opts {
    char *set[MAXENV]; int nset;
    char *unset[MAXENV]; int nunset;
    const char *dir, *out, *log, *pidfile;
    int daemon;
    char **argv;
};

static int logfd = -1;

static void logmsg(const char *fmt, ...)
{
    if (logfd < 0) return;
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n >= sizeof buf) n = sizeof buf - 1;
    if (write(logfd, buf, (size_t)n) < 0) { /* журнал — не критично */ }
}

static void usage(void)
{
    fprintf(stderr, "usage: launch [-e NAME=VALUE]... [-u NAME]... [-C DIR] [-o FILE]\n"
                    "              [-l LOG] [-d [-p PIDFILE]] [--] PROGRAM [ARG...]\n");
    exit(2);
}

/* Записати повідомлення в канал і завершити дитину. Лише async-signal-safe
 * виклики: після fork у дитині не можна покладатися на stdio чи malloc. */
static void child_fail(int wfd, int stage, int err)
{
    struct report r = { stage, err };
    ssize_t n = write(wfd, &r, sizeof r);
    (void)n;
    _exit(stage == ST_EXEC ? (err == ENOENT ? 127 : 126) : 1);
}

/* Усе, що дитина робить між fork і exec. Не повертається.
 * wfd — кінець каналу звіту для запису (з O_CLOEXEC). */
static void child_setup_and_exec(const struct opts *o, int wfd)
{
    if (o->dir && chdir(o->dir) == -1)
        child_fail(wfd, ST_CHDIR, errno);

    for (int i = 0; i < o->nunset; i++)
        unsetenv(o->unset[i]);
    for (int i = 0; i < o->nset; i++)
        putenv(o->set[i]);

    if (o->daemon) {
        int in = open("/dev/null", O_RDONLY | O_CLOEXEC);
        if (in == -1 || dup2(in, 0) == -1)
            child_fail(wfd, ST_OPEN, errno);
    }
    if (o->out || o->daemon) {
        int out = o->out
            ? open(o->out, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644)
            : open("/dev/null", O_WRONLY | O_CLOEXEC);
        if (out == -1 || dup2(out, 1) == -1 || (o->daemon && dup2(out, 2) == -1))
            child_fail(wfd, ST_OPEN, errno);
    }

    execvp(o->argv[0], o->argv);
    child_fail(wfd, ST_EXEC, errno);
}

static const char *stage_name(const struct opts *o, int stage)
{
    switch (stage) {
    case ST_CHDIR: return o->dir;
    case ST_OPEN:  return o->out ? o->out : "/dev/null";
    default:       return o->argv[0];
    }
}

/* Прочитати звіт дитини. 0 — канал закрився без помилки (exec вдався);
 * 1 — у *r помилка; -1 — збій самого read. */
static int read_report(int rfd, struct report *r)
{
    for (;;) {
        ssize_t n = read(rfd, r, sizeof *r);
        if (n == (ssize_t)sizeof *r) return 1;
        if (n == 0) return 0;
        if (n == -1 && errno == EINTR) continue;
        return -1;
    }
}

static pid_t wait_child(pid_t pid, int *status)
{
    pid_t w;
    while ((w = waitpid(pid, status, 0)) == -1 && errno == EINTR)
        ;
    return w;
}

static int exec_code(int stage, int err)
{
    return stage == ST_EXEC ? (err == ENOENT ? 127 : 126) : 1;
}

static int run_foreground(const struct opts *o)
{
    int pfd[2];
    if (pipe2(pfd, O_CLOEXEC) == -1) {
        fprintf(stderr, "launch: pipe: %s\n", strerror(errno));
        return 1;
    }
    fflush(NULL);
    pid_t pid = fork();
    if (pid == -1) {
        fprintf(stderr, "launch: fork: %s\n", strerror(errno));
        return 1;
    }
    if (pid == 0) {
        close(pfd[0]);
        child_setup_and_exec(o, pfd[1]);
    }
    close(pfd[1]);
    logmsg("start pid=%d cmd=%s\n", (int)pid, o->argv[0]);

    struct report r;
    int rr = read_report(pfd[0], &r);
    int rerr = errno;
    close(pfd[0]);

    int status;
    if (wait_child(pid, &status) == -1) {
        fprintf(stderr, "launch: waitpid: %s\n", strerror(errno));
        return 1;
    }
    if (rr == -1) {
        fprintf(stderr, "launch: read: %s\n", strerror(rerr));
        return 1;
    }
    if (rr == 1) {
        logmsg("fail pid=%d cmd=%s error=%s\n", (int)pid, o->argv[0], strerror(r.value));
        fprintf(stderr, "launch: %s: %s\n", stage_name(o, r.stage), strerror(r.value));
        return exec_code(r.stage, r.value);
    }
    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        logmsg("exit pid=%d code=%d\n", (int)pid, code);
        return code;
    }
    if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        logmsg("signal pid=%d sig=%d\n", (int)pid, sig);
        fprintf(stderr, "launch: %s: killed by signal %d (%s)\n",
                o->argv[0], sig, strsignal(sig));
        return 128 + sig;
    }
    return 1;
}

static int run_daemon(const struct opts *o)
{
    int pfd[2];
    if (pipe2(pfd, O_CLOEXEC) == -1) {
        fprintf(stderr, "launch: pipe: %s\n", strerror(errno));
        return 1;
    }
    fflush(NULL);
    pid_t mid = fork();
    if (mid == -1) {
        fprintf(stderr, "launch: fork: %s\n", strerror(errno));
        return 1;
    }
    if (mid == 0) {                         /* проміжний процес */
        close(pfd[0]);
        if (setsid() == -1) _exit(1);
        pid_t d = fork();
        if (d == -1) _exit(1);
        if (d > 0) _exit(0);                /* проміжний виходить, онук — демон */
        struct report pr = { ST_PID, (int)getpid() };
        if (write(pfd[1], &pr, sizeof pr) != (ssize_t)sizeof pr) _exit(1);
        umask(022);
        if (!o->dir && chdir("/") == -1)
            child_fail(pfd[1], ST_CHDIR, errno);
        child_setup_and_exec(o, pfd[1]);
    }
    close(pfd[1]);

    int st;
    wait_child(mid, &st);                   /* інакше проміжний лишиться зомбі */

    struct report r;
    int rr = read_report(pfd[0], &r);
    if (rr != 1 || r.stage != ST_PID) {
        close(pfd[0]);
        fprintf(stderr, "launch: daemon: failed to start\n");
        return 1;
    }
    pid_t dpid = r.value;

    rr = read_report(pfd[0], &r);
    int rerr = errno;
    close(pfd[0]);
    if (rr == -1) {
        fprintf(stderr, "launch: read: %s\n", strerror(rerr));
        return 1;
    }
    if (rr == 1) {
        logmsg("fail pid=%d cmd=%s error=%s\n", (int)dpid, o->argv[0], strerror(r.value));
        fprintf(stderr, "launch: %s: %s\n", stage_name(o, r.stage), strerror(r.value));
        return exec_code(r.stage, r.value);
    }

    if (o->pidfile) {
        FILE *f = fopen(o->pidfile, "we");
        if (!f || fprintf(f, "%d\n", (int)dpid) < 0 || fclose(f) == EOF) {
            fprintf(stderr, "launch: %s: %s\n", o->pidfile, strerror(errno));
            return 1;
        }
    }
    logmsg("daemon pid=%d cmd=%s\n", (int)dpid, o->argv[0]);
    return 0;
}

int main(int argc, char *argv[])
{
    struct opts o = {0};
    int opt;
    while ((opt = getopt(argc, argv, "+e:u:C:o:l:dp:")) != -1) {
        switch (opt) {
        case 'e':
            if (!strchr(optarg, '=') || optarg[0] == '=' || o.nset == MAXENV) usage();
            o.set[o.nset++] = optarg;
            break;
        case 'u':
            if (!*optarg || strchr(optarg, '=') || o.nunset == MAXENV) usage();
            o.unset[o.nunset++] = optarg;
            break;
        case 'C': o.dir = optarg; break;
        case 'o': o.out = optarg; break;
        case 'l': o.log = optarg; break;
        case 'd': o.daemon = 1; break;
        case 'p': o.pidfile = optarg; break;
        default: usage();
        }
    }
    if (optind >= argc || (o.pidfile && !o.daemon)) usage();
    o.argv = argv + optind;

    if (o.log) {
        logfd = open(o.log, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
        if (logfd == -1) {
            fprintf(stderr, "launch: %s: %s\n", o.log, strerror(errno));
            return 1;
        }
    }
    int rc = o.daemon ? run_daemon(&o) : run_foreground(&o);
    if (logfd != -1) close(logfd);
    return rc;
}
