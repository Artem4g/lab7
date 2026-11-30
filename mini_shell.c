#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_LINE 1024
#define MAX_ARGS 64

static void trim_newline(char *s)
{
    size_t len = strlen(s);
    if (len > 0 && s[len - 1] == '\n') {
        s[len - 1] = '\0';
    }
}

static int parse_argv(char *cmd, char *argv[])
{
    int i = 0;
    char *token = strtok(cmd, " \t");
    while (token != NULL && i < MAX_ARGS - 1) {
        argv[i++] = token;
        token = strtok(NULL, " \t");
    }
    argv[i] = NULL;
    return i;
}

static void run_single_command(char *cmd_str)
{
    char *out_file = NULL;
    char *gt = strchr(cmd_str, '>');
    if (gt != NULL) {
        *gt = '\0';
        out_file = gt + 1;
        while (*out_file == ' ' || *out_file == '\t') {
            out_file++;
        }
        size_t olen = strlen(out_file);
        while (olen > 0 && (out_file[olen - 1] == ' ' || out_file[olen - 1] == '\t')) {
            out_file[--olen] = '\0';
        }
        if (*out_file == '\0') {
            fprintf(stderr, "mini_shell: missing output file\n");
            return;
        }
    }

    char *argv[MAX_ARGS];
    if (parse_argv(cmd_str, argv) == 0) {
        return;
    }

    if (strcmp(argv[0], "cd") == 0) {
        const char *target = argv[1] ? argv[1] : getenv("HOME");
        if (!target) {
            target = "/";
        }
        if (chdir(target) == -1) {
            perror("chdir");
        }
        return;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return;
    }

    if (pid == 0) {
        signal(SIGINT, SIG_DFL);

        if (out_file != NULL) {
            int fd = open(out_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd == -1) {
                perror("open");
                _exit(EXIT_FAILURE);
            }
            if (dup2(fd, STDOUT_FILENO) == -1) {
                perror("dup2");
                close(fd);
                _exit(EXIT_FAILURE);
            }
            close(fd);
        }

        execvp(argv[0], argv);
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    if (waitpid(pid, NULL, 0) == -1) {
        perror("waitpid");
    }
}

static void run_pipeline(char *left_str, char *right_str)
{
    char *left_argv[MAX_ARGS];
    char *right_argv[MAX_ARGS];

    if (parse_argv(left_str, left_argv) == 0 || parse_argv(right_str, right_argv) == 0) {
        fprintf(stderr, "mini_shell: invalid pipeline\n");
        return;
    }

    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return;
    }

    pid_t c1 = fork();
    if (c1 == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return;
    }

    if (c1 == 0) {
        signal(SIGINT, SIG_DFL);
        if (dup2(pipefd[1], STDOUT_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }
        close(pipefd[0]);
        close(pipefd[1]);
        execvp(left_argv[0], left_argv);
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    pid_t c2 = fork();
    if (c2 == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        waitpid(c1, NULL, 0);
        return;
    }

    if (c2 == 0) {
        signal(SIGINT, SIG_DFL);
        if (dup2(pipefd[0], STDIN_FILENO) == -1) {
            perror("dup2");
            _exit(EXIT_FAILURE);
        }
        close(pipefd[0]);
        close(pipefd[1]);
        execvp(right_argv[0], right_argv);
        perror("execvp");
        _exit(EXIT_FAILURE);
    }

    close(pipefd[0]);
    close(pipefd[1]);

    if (waitpid(c1, NULL, 0) == -1) {
        perror("waitpid");
    }
    if (waitpid(c2, NULL, 0) == -1) {
        perror("waitpid");
    }
}

int main(void)
{
    signal(SIGINT, SIG_IGN);

    char line[MAX_LINE];

    while (1) {
        printf("myshell> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break;
        }

        trim_newline(line);

        char *p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '\0') {
            continue;
        }

        char copy_for_builtin[MAX_LINE];
        strncpy(copy_for_builtin, p, sizeof(copy_for_builtin) - 1);
        copy_for_builtin[sizeof(copy_for_builtin) - 1] = '\0';
        char *first_tok = strtok(copy_for_builtin, " \t");
        if (first_tok != NULL && strcmp(first_tok, "exit") == 0) {
            break;
        }

        char *pipe_pos = strchr(p, '|');
        if (pipe_pos != NULL) {
            *pipe_pos = '\0';
            run_pipeline(p, pipe_pos + 1);
        } else {
            run_single_command(p);
        }
    }

    return EXIT_SUCCESS;
}
