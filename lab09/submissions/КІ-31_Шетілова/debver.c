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



/* Чи складається проміжок [from, to) лише з літер, цифр і символів з extra */
static int span_ok(const char *from, const char *to, const char *extra)
{
    for (; from < to; from++)
        if (!isalnum((unsigned char)*from) && !strchr(extra, *from))
            return 0;
    return 1;
}

int debver_parse(const char *s, struct debver *v, const char **err)
{
    memset(v, 0, sizeof *v);
    if (s == NULL || *s == '\0')
        return fail(err, "empty version");

    /* Один прохід: відхиляємо пробіли, запам'ятовуємо першу ':' і останній '-' */
    const char *first_colon = NULL, *last_dash = NULL, *end = s;
    for (; *end; end++) {
        if (isspace((unsigned char)*end))
            return fail(err, "version contains whitespace");
        if (*end == ':' && !first_colon)
            first_colon = end;
        else if (*end == '-')
            last_dash = end;
    }

    /* Епоха — усе перед першою двокрапкою */
    const char *up_begin = s;
    if (first_colon) {
        if (first_colon == s)
            return fail(err, "epoch is missing before ':'");
        unsigned long long e = 0;
        for (const char *c = s; c < first_colon; c++) {
            if (!isdigit((unsigned char)*c))
                return fail(err, "epoch must contain digits only");
            e = e * 10 + (unsigned long long)(*c - '0');
            if (e > INT_MAX)
                return fail(err, "epoch is larger than INT_MAX");
        }
        v->epoch = (unsigned)e;
        up_begin = first_colon + 1;
    }

    /* Ревізія — усе після останнього дефіса */
    const char *up_end = end;
    if (last_dash) {
        const char *rev = last_dash + 1;
        size_t rlen = (size_t)(end - rev);
        if (rlen == 0)
            return fail(err, "revision is missing after '-'");
        if (rlen >= DEBVER_MAX)
            return fail(err, "revision does not fit the buffer");
        if (!span_ok(rev, end, ".+~"))
            return fail(err, "revision has a forbidden character");
        memcpy(v->revision, rev, rlen);   /* кінцевий нуль уже є після memset */
        up_end = last_dash;
    }

    /* Версія автора — те, що між ними */
    size_t ulen = (size_t)(up_end - up_begin);
    if (ulen == 0)
        return fail(err, "upstream version is empty");
    if (!isdigit((unsigned char)*up_begin))
        return fail(err, "upstream version should start with a digit");
    if (ulen >= DEBVER_MAX)
        return fail(err, "upstream version does not fit the buffer");
    if (!span_ok(up_begin, up_end, ".+~-:"))
        return fail(err, "upstream version has a forbidden character");
    memcpy(v->upstream, up_begin, ulen);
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

/* Порівнює нецифрові шматки за вагою order(); після виклику *pa і *pb
 * стоять на першій цифрі (або в кінці рядка). */
static int cmp_text(const char **pa, const char **pb)
{
    const char *a = *pa, *b = *pb;
    while ((*a && !isdigit((unsigned char)*a)) ||
           (*b && !isdigit((unsigned char)*b))) {
        int wa = order((unsigned char)*a);
        int wb = order((unsigned char)*b);
        if (wa != wb)
            return wa < wb ? -1 : 1;
        a++;
        b++;
    }
    *pa = a;
    *pb = b;
    return 0;
}

/* Порівнює цифрові шматки як числа, не перетворюючи на int: без провідних
 * нулів довше число більше, а в однакових за довжиною вирішує перша
 * відмінна цифра. Порожній шматок — це 0. */
static int cmp_num(const char **pa, const char **pb)
{
    const char *a = *pa, *b = *pb;
    while (*a == '0')
        a++;
    while (*b == '0')
        b++;
    const char *ea = a, *eb = b;
    while (isdigit((unsigned char)*ea))
        ea++;
    while (isdigit((unsigned char)*eb))
        eb++;
    size_t la = (size_t)(ea - a), lb = (size_t)(eb - b);
    *pa = ea;
    *pb = eb;
    if (la != lb)
        return la < lb ? -1 : 1;
    int r = strncmp(a, b, la);
    return r < 0 ? -1 : (r > 0 ? 1 : 0);
}

int debver_part_cmp(const char *a, const char *b)
{
    while (*a || *b) {
        int r = cmp_text(&a, &b);
        if (r)
            return r;
        r = cmp_num(&a, &b);
        if (r)
            return r;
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
