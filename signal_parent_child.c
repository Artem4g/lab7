#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t got_sigterm = 0;

static void handle_sigterm(int sig)
{
    (void)sig;
    got_sigterm = 1;
    const char msg[] = "Child caught SIGTERM\n";
    write(STDOUT_FILENO, msg, sizeof(msg) - 1);
}

int main(void)
{
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        struct sigaction sa = {0};
        sa.sa_handler = handle_sigterm;
        sigemptyset(&sa.sa_mask);
        sigaction(SIGTERM, &sa, NULL);

        while (!got_sigterm) {
            pause();
        }
        _exit(EXIT_SUCCESS);
    }

    sleep(2);
    if (kill(pid, SIGTERM) == -1) {
        perror("kill");
    }

    waitpid(pid, NULL, 0);
    printf("Parent: child finished\n");

    return EXIT_SUCCESS;
}
