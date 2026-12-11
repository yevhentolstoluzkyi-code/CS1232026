/* calc — калькулятор цілих виразів з відновленням після помилок через
 * setjmp/longjmp (ЛР 5, частина 5).
 *
 * Читає вирази з stdin по одному на рядок і друкує результат або
 * «error: опис». Помилка в рядку не зупиняє роботу: калькулятор
 * переходить до наступного рядка. Наприкінці — «lines=N errors=M»;
 * код завершення 0, якщо помилок не було, інакше 1.
 *
 *   вираз   := доданок (('+' | '-') доданок)*
 *   доданок := множник (('*' | '/') множник)*
 *   множник := ЧИСЛО | '-' множник | '(' вираз ')'
 *
 * У цьому файлі дві навмисні вади (шукайте їх у частині 5 роботи) і TODO 5.
 */
#define _POSIX_C_SOURCE 200809L   /* strdup */
#include <ctype.h>
#include <limits.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEPTH 200

static jmp_buf on_error;            /* куди повертатися після помилки   */
static const char *err_msg;         /* що сталося                       */
static const char *p;               /* поточна позиція в розбираному рядку */

/* Не повертається: стрибає в main, через усі кадри парсера одразу. */
static void fail(const char *msg)
{
    err_msg = msg;
    longjmp(on_error, 1);
}

static void skip_spaces(void)
{
    while (*p == ' ' || *p == '\t') p++;
}

static long long expr(int depth);

static long long factor(int depth)
{
    if (depth > MAX_DEPTH) fail("too deep");
    skip_spaces();
    if (*p == '(') {
        p++;
        long long v = expr(depth + 1);
        skip_spaces();
        if (*p != ')') fail("expected )");
        p++;
        return v;
    }
    if (*p == '-') {
        p++;
        long long v = factor(depth + 1);
        long long nv;
        if (__builtin_sub_overflow(0LL, v, &nv)) fail("overflow");
        return nv;
    }
    if (!isdigit((unsigned char)*p)) fail("syntax error");
    long long v = 0;
    while (isdigit((unsigned char)*p)) {
        long long t;
        if (__builtin_mul_overflow(v, 10LL, &t) ||
            __builtin_add_overflow(t, (long long)(*p - '0'), &v))
            fail("overflow");
        p++;
    }
    return v;
}

static long long term(int depth)
{
    long long v = factor(depth);
    for (;;) {
        skip_spaces();
        char op = *p;
        if (op != '*' && op != '/') return v;
        p++;
        long long r = factor(depth);
        if (op == '*') {
            long long t;
            if (__builtin_mul_overflow(v, r, &t)) fail("overflow");
            v = t;
        } else {
            if (r == 0) fail("division by zero");
            if (v == LLONG_MIN && r == -1) fail("overflow");
            v /= r;
        }
    }
}

static long long expr(int depth)
{
    long long v = term(depth);
    for (;;) {
        skip_spaces();
        char op = *p;
        if (op != '+' && op != '-') return v;
        p++;
        long long r = term(depth);
        long long t;
        if (op == '+' ? __builtin_add_overflow(v, r, &t)
                      : __builtin_sub_overflow(v, r, &t))
            fail("overflow");
        v = t;
    }
}

int main(void)
{
    char buf[1024];
    volatile int lines = 0, errors = 0;     /* вада 1: зіпсовані longjmp */
    char *volatile text = NULL;             /* вада 2: щоб звільнити після longjmp */

    if (setjmp(on_error) != 0) {
        errors++;
        printf("error: %s\n", err_msg);
        free(text);
        text = NULL;
    }

    while (fgets(buf, sizeof buf, stdin)) {
        lines++;
        buf[strcspn(buf, "\n")] = '\0';
        text = strdup(buf);
        if (!text) {
            perror("calc");
            return 2;
        }
        p = text;
        long long v = expr(0);
        skip_spaces();
        if (*p != '\0') fail("trailing garbage");
        printf("%lld\n", v);
        free(text);
        text = NULL;
    }
    printf("lines=%d errors=%d\n", lines, errors);
    return errors ? 1 : 0;
}
