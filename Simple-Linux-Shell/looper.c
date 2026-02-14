#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <signal.h>
#include <string.h>

void handler(int sig)
{
	printf("\nRecieved Signal : %s\n", strsignal(sig));
	fflush(stdout);
	if (sig == SIGTSTP)
	{
		signal(SIGTSTP, SIG_DFL);
		raise(SIGTSTP); 
        signal(SIGCONT, handler);
	}
	else if (sig == SIGINT)
    {
        signal(SIGINT, SIG_DFL);
        raise(SIGINT);
    }
	else if (sig == SIGCONT)
    {
        signal(SIGCONT, SIG_DFL);
        raise(SIGCONT); 
        signal(SIGTSTP, handler);
    }
}

int main(int argc, char **argv)
{

	signal(SIGINT, handler);
	signal(SIGTSTP, handler);
	signal(SIGCONT, handler);
	fflush(stdout);

	while (1)
	{
		sleep(1);
	}

	return 0;
}