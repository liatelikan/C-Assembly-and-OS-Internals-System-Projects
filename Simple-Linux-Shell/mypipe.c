#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

int main(int argc, char **argv)
{
    int myPipefd[2];
    int pid;
    char message[2048] = "";  // buffer for combined message
    if (argc < 2)
    {
        fprintf(stderr, "No message given\n");
        return 1;
    }
    
    // Combine all arguments with spaces
    for (int i = 1; i < argc; i++) {
        strcat(message, argv[i]);
        if (i < argc - 1) {
            strcat(message, " ");  // add space between words
        }
    }
    if (pipe(myPipefd) == -1)
    {
        perror("pipe failed");
        return 1;
    }
    pid = fork();
    if (pid < 0)
    {
        perror("fork failed");
        return 1;
    }
    if (pid == 0)
    {
        close(myPipefd[0]); // close read end
        ssize_t bytes_written = write(myPipefd[1], message, strlen(message) + 1);
        if (bytes_written == -1) {
            perror("child write failed");
            exit(EXIT_FAILURE);
        }
        close(myPipefd[1]); // close write end
        exit(EXIT_SUCCESS);
    }
    else{
        char buffer[1024];
        close(myPipefd[1]); // close write end
        ssize_t bytes_read = read(myPipefd[0], buffer, sizeof(buffer));
        if (bytes_read == -1) {
            perror("parent read failed");
            close(myPipefd[0]); // close read end
            wait(NULL); 
            return 1;
        }
        if (bytes_read > 0) { 
            buffer[bytes_read - 1] = '\0'; // Assuming the last byte read is '\0'
        } else {
            buffer[0] = '\0';
        }
        printf("%s\n", buffer); 
        close(myPipefd[0]); // close read end
        if (wait(NULL) == -1) {
            perror("wait failed");
            return 1;
        }
    return 0;
    }
}