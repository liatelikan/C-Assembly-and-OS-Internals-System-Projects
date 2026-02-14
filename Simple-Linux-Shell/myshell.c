#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <fcntl.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#include <sys/types.h>
#include <sys/wait.h>
#include "LineParser.h"

/* debug flag */
int debugMode = 0;

/* ---------- PIPE EXECUTION (Task 2) ---------- */
/* This function handles commands like: ls | wc -l */
void executePipe(cmdLine *cmd) {
    int fd[2];

    if (pipe(fd) == -1) {
        perror("pipe failed");
        return;
    }

    /* first child (left side of pipe) */
    pid_t c1 = fork();
    if (c1 < 0) {
        perror("fork failed");
        return;
    }

    if (c1 == 0) {
        /* child 1 writes to pipe */
        close(fd[0]);                     /* close read end */
        dup2(fd[1], STDOUT_FILENO);       /* redirect stdout */
        close(fd[1]);

        execvp(cmd->arguments[0], cmd->arguments);
        perror("execvp failed");
        _exit(1);
    }

    /* second child (right side of pipe) */
    pid_t c2 = fork();
    if (c2 < 0) {
        perror("fork failed");
        return;
    }

    if (c2 == 0) {
        /* child 2 reads from pipe */
        close(fd[1]);                     /* close write end */
        dup2(fd[0], STDIN_FILENO);        /* redirect stdin */
        close(fd[0]);

        execvp(cmd->next->arguments[0], cmd->next->arguments);
        perror("execvp failed");
        _exit(1);
    }

    /* parent closes both pipe ends */
    close(fd[0]);
    close(fd[1]);

    /* wait only if both are blocking */
    waitpid(c1, NULL, 0);
    waitpid(c2, NULL, 0);
}


/* ---------- NORMAL COMMAND EXECUTION (Task 1a) ---------- */
void execute(cmdLine *cmd) {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork failed");
        return;
    }

    if (pid>0 && debugMode) {
        fprintf(stderr, "PID: %d\n", pid);
        fprintf(stderr, "Executing command: %s\n", cmd->arguments[0]);
    }

    /* child process */
    if (pid == 0) {
        /* Handle input redirection (< file) */
        if (cmd->inputRedirect != NULL) {
            int input_fd = open(cmd->inputRedirect, O_RDONLY);
            if (input_fd == -1) {
                perror("input redirection failed");
                _exit(1);
            }
            if (dup2(input_fd, STDIN_FILENO) == -1) {
                perror("dup2 input failed");
                close(input_fd);
                _exit(1);
            }
            close(input_fd);
        }

        /* Handle output redirection (> file) */
        if (cmd->outputRedirect != NULL) {
            int output_fd = open(cmd->outputRedirect, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (output_fd == -1) {
                perror("output redirection failed");
                _exit(1);
            }
            if (dup2(output_fd, STDOUT_FILENO) == -1) {
                perror("dup2 output failed");
                close(output_fd);
                _exit(1);
            }
            close(output_fd);
        }

        execvp(cmd->arguments[0], cmd->arguments);
        perror("execvp failed");
        _exit(1);
    }

    /* parent waits for blocking commands */
    if (cmd->blocking) {
        waitpid(pid, NULL, 0);
    }
}


/* ------------------------ MAIN SHELL ------------------------ */
int main(int argc, char **argv) {

    /* check for debug flag */
    if (argc > 1 && strcmp(argv[1], "-d") == 0) {
        debugMode = 1;
    }

    char line[2048];
    char cwd[PATH_MAX];

    while (1) {
        getcwd(cwd, PATH_MAX);
        printf("MYSHELL:%s> ", cwd);

        if (!fgets(line, sizeof(line), stdin))
            break;

        if (strcmp(line, "quit\n") == 0)
            break;

        cmdLine *p = parseCmdLines(line);
        if (!p) continue;

        /* ----- Task 1b: built-in cd ----- */
        if (strcmp(p->arguments[0], "cd") == 0) {
            if (p->argCount < 2) {
                fprintf(stderr, "cd: missing argument\n");
            } else {
                if (chdir(p->arguments[1]) == -1)
                    perror("cd failed");
            }
            freeCmdLines(p);
            continue;
        }

        /* Task 3 */
        if (strcmp(p->arguments[0], "zzzz") == 0 ||
            strcmp(p->arguments[0], "kuku") == 0 ||
            strcmp(p->arguments[0], "blast") == 0) 
        {
            if (p->argCount < 2) {
                fprintf(stderr, "%s: missing process ID argument\n", p->arguments[0]);
            } else {
                pid_t target_pid = (pid_t)atoi(p->arguments[1]);
                int sig = 0;

                if (strcmp(p->arguments[0], "zzzz") == 0) {
                    sig = SIGSTOP; 
                } else if (strcmp(p->arguments[0], "kuku") == 0) {
                    sig = SIGCONT; 
                } else if (strcmp(p->arguments[0], "blast") == 0) {
                    sig = SIGINT;  
                }
                
                if (kill(target_pid, sig) == -1) {
                    perror("kill failed");
                } else if (debugMode) {
                    fprintf(stderr, "Sent signal %d to PID %d\n", sig, target_pid);
                }
            }
            freeCmdLines(p);
            continue;
        }

        /* Task 2 */
        if (p->next != NULL) {
            executePipe(p);
            freeCmdLines(p);
            continue;
        }
        execute(p);
        freeCmdLines(p);
    }

    return 0;
}