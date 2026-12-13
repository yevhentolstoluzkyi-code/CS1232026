/* debver.c — розбір і порівняння версій Debian. ЛР 9, «Системне програмне забезпечення».
 * TODO 1 — debver_parse, TODO 2 — debver_part_cmp. */
#include "debver.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int fail(const char **err, const char *why)
{
    if (err)
        *err = why;
    return -1;
}

static int allowed(const char *s, const char *extra)
{
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && !strchr(extra, *s))
            return 0;
    return 1;
}

int debver_parse(const char *s, struct debver *v, const char **err)
{
    /* TODO 1. Розберіть рядок s за форматом [epoch:]upstream[-revision]
     * (коментар у debver.h; повна таблиця правил — у розділі 4.1 ЛР).
     *   1. Порожній рядок і рядок із пробільними символами — помилка.
     *   2. Епоха — усе до ПЕРШОЇ двокрапки: непорожня, лише цифри,
     *      не більше INT_MAX. Немає двокрапки — епоха 0.
     *   3. Ревізія — усе після ОСТАННЬОГО дефіса в залишку: непорожня,
     *      лише літери, цифри та . + ~. Немає дефіса — ревізія "".
     *   4. Upstream — те, що між ними: непорожній, починається з цифри,
     *      лише літери, цифри та . + ~ - :.
     *   5. Задовгі частини (>= DEBVER_MAX) — помилка, а не переповнення.
     * Для помилки — return fail(err, "коротка причина"); допоміжна allowed()
     * перевіряє, що всі символи рядка — літери, цифри або з набору extra.
     *
     * Каркас кладе весь рядок в upstream: епох і ревізій він не бачить. */
    memset(v, 0, sizeof *v);
    if (s == NULL || *s == '\0')
        return fail(err, "empty version");
    for (const char *p = s; *p; p++)
        if (isspace((unsigned char)*p))
            return fail(err, "whitespace in version");

    /* 1. Епоха — до ПЕРШОЇ двокрапки. Число збираємо по цифрі з перевіркою
     *    межі до множення, тож переповнення unsigned не буває. */
    const char *rest = s;
    const char *colon = strchr(s, ':');
    if (colon) {
        if (colon == s)
            return fail(err, "empty epoch");
        unsigned long e = 0;
        for (const char *p = s; p < colon; p++) {
            if (!isdigit((unsigned char)*p))
                return fail(err, "epoch is not a number");
            if (e > ((unsigned long)INT_MAX - (unsigned long)(*p - '0')) / 10)
                return fail(err, "epoch too big");
            e = e * 10 + (unsigned long)(*p - '0');
        }
        v->epoch = (unsigned)e;
        rest = colon + 1;
    }

    /* 2. Ревізія — після ОСТАННЬОГО дефіса в залишку (strrchr) */
    const char *dash = strrchr(rest, '-');
    size_t ulen = dash ? (size_t)(dash - rest) : strlen(rest);
    if (dash) {
        const char *rev = dash + 1;
        if (*rev == '\0')
            return fail(err, "empty revision");
        if (strlen(rev) >= DEBVER_MAX)
            return fail(err, "revision too long");
        if (!allowed(rev, ".+~"))
            return fail(err, "invalid character in revision");
        memcpy(v->revision, rev, strlen(rev) + 1);
    }

    /* 3. Версія автора — між ними. Довжину перевіряємо ДО копіювання. */
    if (ulen == 0)
        return fail(err, "empty upstream version");
    if (ulen >= DEBVER_MAX)
        return fail(err, "upstream version too long");
    memcpy(v->upstream, rest, ulen);
    v->upstream[ulen] = '\0';
    if (!isdigit((unsigned char)v->upstream[0]))
        return fail(err, "upstream version must start with a digit");
    if (!allowed(v->upstream, ".+~-:"))
        return fail(err, "invalid character in upstream version");
    return 0;
}

/* Вага символу в нецифровій частині: ~ менша за все, навіть за кінець
 * рядка; кінець рядка — 0; літери — за кодом; решта — після літер. */
static int order(int c)
{
    if (c == '~')
        return -1;
    if (c == '\0' || isdigit(c))
        return 0;
    if (isalpha(c))
        return c;
    return c + 256;
}

int debver_part_cmp(const char *a, const char *b)
{
    /* TODO 2. Чергуємо: нецифровий шматок, цифровий шматок, ... */
    while (*a || *b) {
        /* Нецифровий шматок: посимвольно за вагою order(). Коли один рядок
         * дійшов до цифри чи кінця, order дає 0 — «кінець шматка». */
        while ((*a && !isdigit((unsigned char)*a)) ||
               (*b && !isdigit((unsigned char)*b))) {
            int oa = order((unsigned char)*a);
            int ob = order((unsigned char)*b);
            if (oa != ob)
                return oa - ob;
            /* рівні ваги — обидва символи не цифри (вага 0 буває лише в
             * кінця/цифри, а тоді цикл не пішов би далі за обома) */
            a++;
            b++;
        }
        /* Цифровий шматок: як число, але без перетворення на int —
         * пропускаємо провідні нулі й порівнюємо довжини, потім цифри. */
        while (*a == '0')
            a++;
        while (*b == '0')
            b++;
        const char *da = a, *db = b;
        while (isdigit((unsigned char)*a))
            a++;
        while (isdigit((unsigned char)*b))
            b++;
        size_t la = (size_t)(a - da), lb = (size_t)(b - db);
        if (la != lb)
            return la < lb ? -1 : 1;   /* довше число більше */
        int r = memcmp(da, db, la);    /* однакова довжина — перша різна цифра */
        if (r)
            return r < 0 ? -1 : 1;
    }
    return 0;
}

int debver_cmp(const struct debver *a, const struct debver *b)
{
    if (a->epoch != b->epoch)
        return a->epoch < b->epoch ? -1 : 1;
    int r = debver_part_cmp(a->upstream, b->upstream);
    if (r)
        return r;
    return debver_part_cmp(a->revision, b->revision);
}

void debver_format(const struct debver *v, char *buf, unsigned long size)
{
    if (v->epoch)
        snprintf(buf, size, "%u:%s%s%s", v->epoch, v->upstream,
                 v->revision[0] ? "-" : "", v->revision);
    else
        snprintf(buf, size, "%s%s%s", v->upstream,
                 v->revision[0] ? "-" : "", v->revision);
}
