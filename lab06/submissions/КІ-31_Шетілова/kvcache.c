/* kvcache — сховище «ключ → значення», яке працює годинами (ЛР 6, частина 4).
 *
 * Читає команди зі stdin, по одній на рядок, і відповідає в stdout:
 *
 *   SET КЛЮЧ ЗНАЧЕННЯ   → OK              (значення — решта рядка, з пробілами)
 *   GET КЛЮЧ            → ЗНАЧЕННЯ або (nil)
 *   DEL КЛЮЧ            → 1, якщо ключ був, інакше 0
 *   HISTORY             → history К1 К2 …  (до 16 останніх ключів GET, новіші першими)
 *   STATS               → keys N inuse_kb K
 *   інше                → error: usage
 *
 * Програма працює правильно: тест функцій проходить. Але пам'ять вона
 * використовує неправильно — у ній кілька витоків різного роду. Знайдіть
 * їх інструментами з частини 4 і виправте. Завдання позначено TODO 4 і TODO 5.
 */
#define _GNU_SOURCE
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HIST_SHOW 16

struct entry {
    char *key;
    char *val;
    struct entry *next;
};

struct kv {
    struct entry **bucket;
    size_t nbucket;
    size_t count;
};

/* Історія запитів GET: кільцевий буфер на HIST_SHOW рядків.
 * Шаблон: ріст без межі. Список ріс із кожним GET, а потрібні лише 16. */
static char *hist[HIST_SHOW];
static size_t hist_head;           /* куди писати наступний ключ */
static size_t hist_count;          /* скільки слотів зайнято (≤ HIST_SHOW) */

static void *xmalloc(size_t n)
{
    void *p = malloc(n);
    if (!p) { perror("kvcache"); exit(1); }
    return p;
}

static char *xstrdup(const char *s)
{
    char *p = strdup(s);
    if (!p) { perror("kvcache"); exit(1); }
    return p;
}

static uint64_t fnv1a(const char *s)
{
    uint64_t h = 1469598103934665603ULL;
    for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; }
    return h;
}

/* ---------------- таблиця ---------------- */

static void kv_init(struct kv *t, size_t nbucket)
{
    t->bucket = calloc(nbucket, sizeof *t->bucket);
    if (!t->bucket) { perror("kvcache"); exit(1); }
    t->nbucket = nbucket;
    t->count = 0;
}

static struct entry **kv_slot(struct kv *t, const char *key)
{
    struct entry **pp = &t->bucket[fnv1a(key) % t->nbucket];
    while (*pp && strcmp((*pp)->key, key) != 0)
        pp = &(*pp)->next;
    return pp;                     /* *pp — запис з ключем або NULL */
}

/* Ключ і значення копіюються: виклик не передає їх у власність таблиці. */
static void kv_set(struct kv *t, const char *key, const char *val)
{
    struct entry **pp = kv_slot(t, key);
    if (*pp) {
        /* Шаблон: перезапис без звільнення. Старе значення губилося. */
        char *nv = xstrdup(val);
        free((*pp)->val);
        (*pp)->val = nv;
        return;
    }
    struct entry *e = xmalloc(sizeof *e);
    e->key = xstrdup(key);
    e->val = xstrdup(val);
    e->next = NULL;
    *pp = e;
    t->count++;
}

static const char *kv_get(struct kv *t, const char *key)
{
    struct entry *e = *kv_slot(t, key);
    return e ? e->val : NULL;
}

static int kv_del(struct kv *t, const char *key)
{
    struct entry **pp = kv_slot(t, key);
    struct entry *e = *pp;
    if (!e) return 0;
    *pp = e->next;
    /* Шаблон: структура без полів. free(e) лишав ключ і значення сиротами. */
    free(e->key);
    free(e->val);
    free(e);
    t->count--;
    return 1;
}

/* TODO 4. Звільнити всю пам'ять таблиці. */
static void kv_destroy(struct kv *t)
{
    /* Шаблон: знищення контейнера. Спершу записи з ключами й значеннями,
     * потім масив кошиків. next читаємо ДО free запису. */
    for (size_t i = 0; i < t->nbucket; i++) {
        struct entry *e = t->bucket[i];
        while (e) {
            struct entry *next = e->next;
            free(e->key);
            free(e->val);
            free(e);
            e = next;
        }
    }
    free(t->bucket);
    t->bucket = NULL;
    t->nbucket = t->count = 0;
}

/* ---------------- історія ---------------- */

/* TODO 5. Історії потрібні лише HIST_SHOW останніх ключів, а список
 * росте з кожним GET. Замініть його кільцевим буфером на HIST_SHOW
 * рядків і не забудьте звільнити його наприкінці роботи. */
static void history_add(const char *key)
{
    char *copy = xstrdup(key);
    free(hist[hist_head]);                      /* найстаріший ключ витісняється */
    hist[hist_head] = copy;
    hist_head = (hist_head + 1) % HIST_SHOW;
    if (hist_count < HIST_SHOW) hist_count++;
}

static void history_print(void)
{
    fputs("history", stdout);
    for (size_t i = 0; i < hist_count; i++)     /* новіші першими */
        printf(" %s", hist[(hist_head + HIST_SHOW - 1 - i) % HIST_SHOW]);
    putchar('\n');
}

static void history_free(void)
{
    for (size_t i = 0; i < HIST_SHOW; i++) {
        free(hist[i]);
        hist[i] = NULL;
    }
    hist_head = hist_count = 0;
}

/* ---------------- ввід ---------------- */

/* Прочитати рядок довільної довжини без '\n' у буфер *buf місткістю *cap,
 * який росте за потреби. NULL — кінець вводу або брак пам'яті. */
static char *read_line(FILE *f, char **buf, size_t *cap)
{
    size_t len = 0;
    int c;
    while ((c = getc(f)) != EOF && c != '\n') {
        if (len + 1 >= *cap) {
            *cap = *cap ? 2 * *cap : 64;
            /* Шаблон: p = realloc(p, n). При відмові realloc повертає NULL, а старий
             * блок лишається живим, і єдиний вказівник на нього затирається.
             * Тому результат йде в окрему змінну. */
            char *tmp = realloc(*buf, *cap);
            if (!tmp) {                        /* пам'яті немає — далі не читаємо */
                free(*buf);
                *buf = NULL;
                *cap = 0;
                return NULL;
            }
            *buf = tmp;
        }
        (*buf)[len++] = (char)c;
    }
    if (c == EOF && len == 0) return NULL;
    if (!*buf) {                               /* порожній рядок на самому початку */
        *buf = xmalloc(1);
        *cap = 1;
    }
    (*buf)[len] = '\0';
    return *buf;
}

/* ---------------- команди ---------------- */

static void execute(struct kv *t, char *line)
{
    char *cmd = strtok(line, " ");
    if (!cmd) { puts("error: usage"); return; }

    if (strcmp(cmd, "SET") == 0) {
        char *k = strtok(NULL, " ");
        if (!k) { puts("error: usage"); return; }
        /* Шаблон: ранній вихід. Копія ключа губилася на return без значення.
         * kv_set і так копіює ключ, тому зайва копія не потрібна. */
        char *val = strtok(NULL, "");          /* решта рядка */
        if (!val) { puts("error: usage"); return; }
        kv_set(t, k, val);
        puts("OK");
    } else if (strcmp(cmd, "GET") == 0) {
        char *key = strtok(NULL, " ");
        if (!key) { puts("error: usage"); return; }
        const char *v = kv_get(t, key);
        puts(v ? v : "(nil)");
        history_add(key);
    } else if (strcmp(cmd, "DEL") == 0) {
        char *key = strtok(NULL, " ");
        if (!key) { puts("error: usage"); return; }
        puts(kv_del(t, key) ? "1" : "0");
    } else if (strcmp(cmd, "HISTORY") == 0) {
        history_print();
    } else if (strcmp(cmd, "STATS") == 0) {
        struct mallinfo2 mi = mallinfo2();
        printf("keys %zu inuse_kb %zu\n", t->count, mi.uordblks / 1024);
    } else {
        puts("error: usage");
    }
}

int main(void)
{
    struct kv t;
    kv_init(&t, 1024);
    char *buf = NULL, *line;
    size_t cap = 0;
    while ((line = read_line(stdin, &buf, &cap)) != NULL)
        execute(&t, line);
    free(buf);
    history_free();
    kv_destroy(&t);
    return 0;
}
