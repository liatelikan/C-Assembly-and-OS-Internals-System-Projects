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
#include <errno.h> 

#define TERMINATED  -1
#define RUNNING 1
#define SUSPENDED 0

typedef struct process{ //taken from moodle
    cmdLine* cmd;                         
    pid_t pid;                            
    int status;                          
    struct process *next;                
} process;

int debugMode = 0;

void addProcess(process** process_list, cmdLine* cmd, pid_t pid) {
    process *new_proc = malloc(sizeof(process));
    new_proc->cmd = cmd;
    new_proc->pid = pid;
    new_proc->status = RUNNING;
    new_proc->next = *process_list;
    *process_list = new_proc;
}

char* getStatusString(int status) {
    if (status == TERMINATED) return "Terminated";
    if (status == RUNNING) return "Running";
    if (status == SUSPENDED) return "Suspended";
    return "Unknown";
}

void updateProcessStatus(process* p, int wait_flags) {
    int status;
    int ret = waitpid(p->pid, &status, wait_flags);
    
    if (ret == -1) {
        if (errno == ECHILD) { //process doesnt exist 
            p->status = TERMINATED;
        }
    } else if (ret > 0) {
        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            p->status = TERMINATED;
        } else if (WIFSTOPPED(status)) {
            p->status = SUSPENDED;
        } else if (WIFCONTINUED(status)) {
            p->status = RUNNING;
        }
    }
}

void printProcessList(process** process_list) {
    printf("PID\tCommand\tSTATUS\n");
    
    process *curr = *process_list;
    process *prev = NULL;
    
    while (curr != NULL) {
        updateProcessStatus(curr, WNOHANG | WUNTRACED | WCONTINUED);
        printf("%d\t%s\t%s\n", curr->pid, curr->cmd->arguments[0], getStatusString(curr->status));
        
        if (curr->status == TERMINATED) {
            process *to_delete = curr;
            
            /* Remove from list */
            if (prev == NULL) {
                *process_list = curr->next;
                curr = *process_list;
            } else {
                prev->next = curr->next;
                curr = curr->next;
            }

            /* Clean up memory: Only free cmd if it's not part of a pipe chain or is the head */
            if (to_delete->cmd->next == NULL) freeCmdLines(to_delete->cmd); 
            free(to_delete);
        } else {
            prev = curr;
            curr = curr->next;
        }
    }
}

void freeProcessList(process* p_list) {
    process *curr = p_list;
    while (curr != NULL) {
        process *temp = curr;
        curr = curr->next;
        if (temp->cmd->next == NULL) freeCmdLines(temp->cmd);
        free(temp);
    }
}

void executePipe(cmdLine *cmd, process** process_list) {
    if (cmd->outputRedirect != NULL) {
        fprintf(stderr, "Error: Output redirection on the left side of the pipe is invalid.\n");
        return;
    }
    if (cmd->next->inputRedirect != NULL) {
        fprintf(stderr, "Error: Input redirection on the right side of the pipe is invalid.\n");
        return;
    }

    int fd[2];
    if (pipe(fd) == -1) {
        perror("pipe failed");
        return;
    }

    pid_t c1 = fork();
    if (c1 < 0) {
        perror("fork failed");
        return;
    }

    if (c1 == 0) {
        if (cmd->inputRedirect != NULL) {
            int input_fd = open(cmd->inputRedirect, O_RDONLY);
            if (input_fd == -1) {
                perror("input redirection failed");
                _exit(1);
            }
            dup2(input_fd, STDIN_FILENO);
            close(input_fd);
        }

        close(fd[0]);                    
        dup2(fd[1], STDOUT_FILENO);      
        close(fd[1]);

        execvp(cmd->arguments[0], cmd->arguments);
        perror("execvp failed");
        _exit(1);
    }

    addProcess(process_list, cmd, c1); //add child 1 to process list
    pid_t c2 = fork();
    if (c2 < 0) {
        perror("fork failed");
        return;
    }

    if (c2 == 0) {
        if (cmd->next->outputRedirect != NULL) {
            int output_fd = open(cmd->next->outputRedirect, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (output_fd == -1) {
                perror("output redirection failed");
                _exit(1);
            }
            dup2(output_fd, STDOUT_FILENO);
            close(output_fd);
        }

        close(fd[1]);                     
        dup2(fd[0], STDIN_FILENO);        
        close(fd[0]);

        execvp(cmd->next->arguments[0], cmd->next->arguments);
        perror("execvp failed");
        _exit(1);
    }

    addProcess(process_list, cmd->next, c2); //add child 2 to process list
    close(fd[0]);
    close(fd[1]);
    if (cmd->blocking) { //only wait if blocking
        waitpid(c1, NULL, 0);
        waitpid(c2, NULL, 0);
    }
}


void execute(cmdLine *cmd, process** process_list) {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork failed");
        return;
    }
    if (pid > 0) {
        addProcess(process_list, cmd, pid);
        if (debugMode) {
            fprintf(stderr, "PID: %d\n", pid);
            fprintf(stderr, "Executing command: %s\n", cmd->arguments[0]);
        }
        if (cmd->blocking) {
            waitpid(pid, NULL, 0);
        }
    }

    if (pid == 0) {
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

    if (cmd->blocking) {
        waitpid(pid, NULL, 0);
    }
}

int main(int argc, char **argv) {

    if (argc > 1 && strcmp(argv[1], "-d") == 0) {
        debugMode = 1;
    }
    process *process_list = NULL;
    char line[2048];
    char cwd[PATH_MAX];

    while (1) {
        getcwd(cwd, PATH_MAX);
        printf("MYSHELL:%s> ", cwd);

        if (!fgets(line, sizeof(line), stdin))
            break;

        if (strcmp(line, "quit\n") == 0){
            freeProcessList(process_list);
            break;
        }
            

        cmdLine *p = parseCmdLines(line);
        if (!p) continue;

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

        if (strcmp(p->arguments[0], "procs") == 0) {
            printProcessList(&process_list);
            freeCmdLines(p);
            continue;
        }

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

        if (p->next != NULL) {
            executePipe(p, &process_list); //pipe command without free p
            continue;
        }
        execute(p, &process_list);
    }
    return 0;
}