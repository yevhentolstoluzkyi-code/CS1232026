#include <stdio.h>
#include <string.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: minigrep PATTERN FILE\n");
        return 2;
    }

    FILE *f = fopen(argv[2], "r");
    if (f == NULL) {
        fprintf(stderr, "Cannot open file\n");
        return 2;
    }

    char *line = NULL;
    size_t size = 0;
    int n = 0;
    int found = 0;

    while (getline(&line, &size, f) != -1) {
        n++;
        if (strstr(line, argv[1]) != NULL) {
            printf("%d:%s", n, line);
            if (line[strlen(line) - 1] != '\n')
                printf("\n");
            found = 1;
        }
    }

    int error = ferror(f);
    free(line);
    fclose(f);

    if (error) {
        fprintf(stderr, "Cannot read file\n");
        return 2;
    }

    return found ? 0 : 1;
}
