/* minigrep: друкує рядки файлу, що містять заданий підрядок. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Використання: %s ШАБЛОН ФАЙЛ\n", argv[0]);
        return 2;
    }

    FILE *f = fopen(argv[2], "r");
    if (f == NULL) {
        perror(argv[2]);
        return 2;
    }

    char *line = NULL; /* буфер виділить і збільшить сама getline */
    size_t cap = 0;    /* поточний розмір буфера */
    ssize_t len;       /* довжина прочитаного рядка */
    unsigned long no = 0;
    int found = 0;

    while ((len = getline(&line, &cap, f)) != -1) {
        no++;

        /* прибираємо кінець рядка (\n або \r\n), як це робить lines() у Rust */
        if (len > 0 && line[len - 1] == '\n') {
            line[--len] = '\0';
            if (len > 0 && line[len - 1] == '\r') {
                line[--len] = '\0';
            }
        }

        if (strstr(line, argv[1]) != NULL) {
            printf("%lu:%s\n", no, line);
            found = 1;
        }
    }

    /* getline повертає -1 і в кінці файлу, і при помилці: розрізняємо */
    int failed = !feof(f);
    if (failed) {
        perror(argv[2]);
    }

    free(line); /* один free на весь цикл: буфер перевикористовується */
    fclose(f);

    if (failed) {
        return 2;
    }
    return found ? 0 : 1;
}
