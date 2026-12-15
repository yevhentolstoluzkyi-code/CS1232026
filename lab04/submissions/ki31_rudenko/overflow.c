/* overflow.c – безопасная проверка переполнения без Undefined Behavior. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

/* Способ 1: проверка границ INT_MAX / INT_MIN до выполнения сложения.
 * Способ 2 (эквивалентный встроенный интринсик GCC/Clang):
 *   return __builtin_add_overflow(a, b, out) ? -1 : 0;
 */
static int add_checked(int a, int b, int *out)
{
    if ((b > 0 && a > INT_MAX - b) || (b < 0 && a < INT_MIN - b))
        return -1;
    *out = a + b;
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "usage: overflow A B\n");
        return 2;
    }
    int r;
    if (add_checked(atoi(argv[1]), atoi(argv[2]), &r) != 0)
        puts("overflow detected");
    else
        printf("sum = %d\n", r);
    return 0;
}
