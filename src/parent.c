#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    /* Без этого запись в pipe1 после смерти child убьёт parent сигналом SIGPIPE */
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return 1;
    }

    char *line = NULL;
    size_t cap = 0;
    ssize_t n;

    printf("[parent pid=%d] введите имя файла: ", getpid());
    fflush(stdout);
    n = getline(&line, &cap, stdin);
    if (n > 0 && line[n - 1] == '\n') {
        line[--n] = '\0';
    }
    if (n <= 0) {
        fprintf(stderr, "parent: не введено имя файла\n");
        free(line);
        return 1;
    }

    int pipe1[2], pipe2[2];
    if (pipe(pipe1) == -1) {
        perror("pipe1");
        free(line);
        return 1;
    }
    if (pipe(pipe2) == -1) {
        perror("pipe2");
        close(pipe1[0]);
        close(pipe1[1]);
        free(line);
        return 1;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        free(line);
        return 1;
    }

    if (pid == 0) {
        if (dup2(pipe1[0], STDIN_FILENO) == -1 || dup2(pipe2[1], STDOUT_FILENO) == -1) {
            perror("dup2");
            _exit(1);
        }
        if (close(pipe1[0]) == -1 || close(pipe1[1]) == -1 ||
            close(pipe2[0]) == -1 || close(pipe2[1]) == -1) {
            perror("close");
            _exit(1);
        }
        execl("./child", "child", line, NULL);
        perror("execl");
        _exit(1);
    }

    /* Ненужные концы закрываем, иначе read никогда не получит EOF */
    if (close(pipe1[0]) == -1 || close(pipe2[1]) == -1) {
        perror("close");
    }
    printf("[parent pid=%d] создан child pid=%d. Вводите числа, Ctrl+D — выход\n", getpid(), pid);

    char reply[256];
    while ((n = getline(&line, &cap, stdin)) != -1) {
        if (line[n - 1] != '\n') {
            line[n++] = '\n';
        }
        if (write(pipe1[1], line, n) != n) {
            perror("parent: write pipe1");
            break;
        }
        ssize_t r = read(pipe2[0], reply, sizeof(reply) - 1);
        if (r == -1) {
            perror("parent: read pipe2");
            break;
        }
        if (r == 0) {
            fprintf(stderr, "parent: child закрыл pipe2\n");
            break;
        }
        reply[r] = '\0';
        printf("[parent pid=%d] от child: %s", getpid(), reply);
    }
    if (ferror(stdin)) {
        perror("parent: read stdin");
    }

    if (close(pipe1[1]) == -1) {
        perror("close");
    }
    int status;
    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        free(line);
        return 1;
    }
    if (close(pipe2[0]) == -1) {
        perror("close");
    }
    free(line);

    if (WIFEXITED(status)) {
        printf("[parent pid=%d] child завершился с кодом %d\n", getpid(), WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("[parent pid=%d] child убит сигналом %d\n", getpid(), WTERMSIG(status));
    }
    return 0;
}
