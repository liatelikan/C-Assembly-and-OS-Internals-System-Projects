#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main() {
    int pipefd[2];
    pid_t pid1, pid2;

    if (pipe(pipefd) == -1) {
        perror("pipe");
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "(parent_process>forking…)\n");

    pid1 = fork();
    if (pid1 == -1) {
        perror("fork");
        exit(EXIT_FAILURE);
    }

    if (pid1 == 0) {
        fprintf(stderr, "(child1>redirecting stdout to the write end of the pipe…)\n");
        close(STDOUT_FILENO);

        if (dup(pipefd[1]) == -1) {
            perror("dup");
            exit(EXIT_FAILURE);
        }
        close(pipefd[1]);
        close(pipefd[0]);

        char *args[] = {"ls", "-lsa", NULL};
        fprintf(stderr, "(child1>going to execute cmd: …)\n");
        execvp(args[0], args);
        perror("execvp child1");
        _exit(EXIT_FAILURE);
    } else {
        fprintf(stderr, "(parent_process>created process with id: %d)\n", pid1);
        
        fprintf(stderr, "(parent_process>closing the write end of the pipe…)\n");
        close(pipefd[1]); //step4

        pid2 = fork();
        if (pid2 == -1) {
            perror("fork");
            exit(EXIT_FAILURE);
        }

        if (pid2 == 0) {
            fprintf(stderr, "(child2>redirecting stdin to the read end of the pipe…)\n");
            close(STDIN_FILENO);

            if (dup(pipefd[0]) == -1) {
                perror("dup");
                exit(EXIT_FAILURE);
            }

            close(pipefd[0]); //step7
            char *args[] = {"tail", "-n", "3", NULL};
            fprintf(stderr, "(child2>going to execute cmd: …)\n");
            execvp(args[0], args);

            perror("execvp child2");
            _exit(EXIT_FAILURE);
        } else {
            fprintf(stderr, "(parent_process>created process with id: %d)\n", pid2);

            fprintf(stderr, "(parent_process>closing the read end of the pipe…)\n");
            close(pipefd[0]);

            fprintf(stderr, "(parent_process>waiting for child processes to terminate…)\n");
            waitpid(pid1, NULL, 0); //step8
            waitpid(pid2, NULL, 0);

            fprintf(stderr, "(parent_process>exiting…)\n");
        }
    }

    return 0;
}
