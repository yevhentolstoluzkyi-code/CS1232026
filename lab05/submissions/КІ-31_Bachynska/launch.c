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
    if (logfd > STDERR_FILENO)
        close(logfd);

    if (o->dir && chdir(o->dir) == -1)
        child_fail(wfd, ST_CHDIR, errno);

    for (int i = 0; i < o->nunset; i++) {
        if (unsetenv(o->unset[i]) == -1)
            child_fail(wfd, ST_EXEC, errno);
    }

    for (int i = 0; i < o->nset; i++) {
        if (putenv(o->set[i]) == -1)
            child_fail(wfd, ST_EXEC, errno);
    }

    if (o->out) {
        int fd = open(o->out, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd == -1)
            child_fail(wfd, ST_OPEN, errno);

        if (dup2(fd, STDOUT_FILENO) == -1)
            child_fail(wfd, ST_OPEN, errno);

        if (fd != STDOUT_FILENO)
            close(fd);
    }

    if (o->daemon) {
        if (!o->out) {
            int nullfd = open("/dev/null", O_WRONLY);
            if (nullfd == -1)
                child_fail(wfd, ST_OPEN, errno);

            if (dup2(nullfd, STDOUT_FILENO) == -1 ||
                dup2(nullfd, STDERR_FILENO) == -1)
                child_fail(wfd, ST_OPEN, errno);

            if (nullfd != STDOUT_FILENO && nullfd != STDERR_FILENO)
                close(nullfd);
        } else {
            if (dup2(STDOUT_FILENO, STDERR_FILENO) == -1)
                child_fail(wfd, ST_OPEN, errno);
        }

        int infd = open("/dev/null", O_RDONLY);
        if (infd == -1)
            child_fail(wfd, ST_OPEN, errno);

        if (dup2(infd, STDIN_FILENO) == -1)
            child_fail(wfd, ST_OPEN, errno);

        if (infd != STDIN_FILENO)
            close(infd);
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

static int run_foreground(const struct opts *o)
{
    int pfd[2];

    if (pipe2(pfd, O_CLOEXEC) == -1) {
        perror("launch: pipe2");
        return 1;
    }

    fflush(NULL);
    pid_t pid = fork();

    if (pid == -1) {
        int err = errno;
        close(pfd[0]);
        close(pfd[1]);
        errno = err;
        perror("launch: fork");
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
    int read_errno = errno;
    close(pfd[0]);

    if (rr == -1) {
        errno = read_errno;
        perror("launch: read");
    } else if (rr == 1) {
        fprintf(stderr, "launch: %s: %s\n",
                stage_name(o, r.stage), strerror(r.value));
    }

    int status;
    if (wait_child(pid, &status) == -1) {
        perror("launch: waitpid");
        return 1;
    }

    if (rr == -1)
        return 1;

    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        logmsg("exit pid=%d code=%d\n", (int)pid, code);
        return code;
    }

    if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        const char *desc = strsignal(sig);
        fprintf(stderr, "launch: %s: killed by signal %d (%s)\n",
                o->argv[0], sig, desc ? desc : "unknown");
        logmsg("signal pid=%d sig=%d\n", (int)pid, sig);
        return 128 + sig;
    }

    return 1;
}

static int run_daemon(const struct opts *o)
{
    int pfd[2];

    if (pipe2(pfd, O_CLOEXEC) == -1) {
        perror("launch: pipe2");
        return 1;
    }

    fflush(NULL);
    pid_t pid = fork();

    if (pid == -1) {
        int err = errno;
        close(pfd[0]);
        close(pfd[1]);
        errno = err;
        perror("launch: fork");
        return 1;
    }

    if (pid == 0) {
        close(pfd[0]);

        if (setsid() == -1)
            child_fail(pfd[1], ST_PID, errno);

        pid_t second = fork();

        if (second == -1)
            child_fail(pfd[1], ST_PID, errno);

        if (second > 0)
            _exit(0);

        umask(022);

        if (!o->dir && chdir("/") == -1)
            child_fail(pfd[1], ST_CHDIR, errno);

        struct report r = { ST_PID, (int)getpid() };
        if (write(pfd[1], &r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);

        child_setup_and_exec(o, pfd[1]);
    }

    close(pfd[1]);

    int status;
    if (wait_child(pid, &status) == -1) {
        close(pfd[0]);
        perror("launch: waitpid");
        return 1;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        close(pfd[0]);
        fprintf(stderr, "launch: daemon intermediate process failed\n");
        return 1;
    }

    struct report r;
    int rr = read_report(pfd[0], &r);

    if (rr != 1 || r.stage != ST_PID) {
        close(pfd[0]);

        if (rr == 1) {
            fprintf(stderr, "launch: %s: %s\n",
                    stage_name(o, r.stage), strerror(r.value));

            if (r.stage == ST_EXEC)
                return r.value == ENOENT ? 127 : 126;
        } else if (rr == -1) {
            perror("launch: read");
        } else {
            fprintf(stderr, "launch: daemon failed before reporting PID\n");
        }

        return 1;
    }

    pid_t daemon_pid = (pid_t)r.value;

    rr = read_report(pfd[0], &r);
    close(pfd[0]);

    if (rr == 1) {
        fprintf(stderr, "launch: %s: %s\n",
                stage_name(o, r.stage), strerror(r.value));

        if (r.stage == ST_EXEC)
            return r.value == ENOENT ? 127 : 126;

        return 1;
    }

    if (rr == -1) {
        perror("launch: read");
        return 1;
    }

    if (o->pidfile) {
        int fd = open(o->pidfile, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd == -1) {
            perror("launch: pidfile");
            return 1;
        }

        char buf[32];
        int n = snprintf(buf, sizeof buf, "%d\n", (int)daemon_pid);
        if (n < 0 || write(fd, buf, (size_t)n) != n) {
            int err = errno;
            close(fd);
            errno = err;
            perror("launch: write pidfile");
            return 1;
        }

        if (close(fd) == -1) {
            perror("launch: close pidfile");
            return 1;
        }
    }

    logmsg("daemon pid=%d cmd=%s\n", (int)daemon_pid, o->argv[0]);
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
        logfd = open(o.log, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (logfd == -1) {
            fprintf(stderr, "launch: %s: %s\n", o.log, strerror(errno));
            return 1;
        }
    }
    int rc = o.daemon ? run_daemon(&o) : run_foreground(&o);
    if (logfd != -1) close(logfd);
    return rc;
}
