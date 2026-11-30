#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    int pipefd[2];

    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        /* Закриваємо невикористовуваний write end */
        close(pipefd[1]);

        char buffer[128];
        ssize_t n;

        while ((n = read(pipefd[0], buffer, sizeof(buffer) - 1)) > 0) {
            buffer[n] = '\0';
            printf("Child chunk: %s", buffer);
        }

        if (n == -1) {
            perror("read");
            close(pipefd[0]);
            exit(EXIT_FAILURE);
        }

        printf("Child reached EOF\n");
        close(pipefd[0]);
        exit(EXIT_SUCCESS);
    }

    close(pipefd[0]);

    const char msg[] = "Line 1 from parent\nLine 2 from parent\n";
    if (write(pipefd[1], msg, strlen(msg)) == -1) {
        perror("write");
    }

    /* Якщо не закрити pipefd[1], child чекатиме EOF вічно */
    close(pipefd[1]);
    waitpid(pid, NULL, 0);

    return EXIT_SUCCESS;
}
