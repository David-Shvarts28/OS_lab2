#include <ctype.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int parse_sum(const char *s, float *sum) {
    int count = 0;
    char *end;
    *sum = 0;

    float x = strtof(s, &end);
    while (end != s) {
        if (*end != '\0' && !isspace((unsigned char)*end)) {
            return -1;
        }
        *sum += x;
        count++;
        s = end;
        x = strtof(s, &end);
    }

    while (isspace((unsigned char)*s)) {
        s++;
    }
    if (*s != '\0' || count == 0) {
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <file>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        perror("child: open");
        return 1;
    }
    fprintf(stderr, "[child pid=%d] открыл файл %s\n", (int)getpid(), argv[1]);

    char *line = NULL;
    size_t cap = 0;
    int exit_code = 0;

    while (getline(&line, &cap, stdin) != -1) {
        float sum;
        int written;

        if (parse_sum(line, &sum) == 0) {
            if (dprintf(fd, "%g\n", sum) < 0) {
                perror("child: write file");
                exit_code = 1;
                break;
            }
            written = dprintf(STDOUT_FILENO, "сумма = %g\n", sum);
        } else {
            written = dprintf(STDOUT_FILENO, "ошибка: нужны числа float через пробел\n");
        }

        if (written < 0) {
            perror("child: write pipe2");
            exit_code = 1;
            break;
        }
    }
    if (ferror(stdin)) {
        perror("child: read pipe1");
        exit_code = 1;
    }

    free(line);
    if (close(fd) < 0) {
        perror("child: close");
        exit_code = 1;
    }
    fprintf(stderr, "[child pid=%d] завершаюсь\n", getpid());
    return exit_code;
}
