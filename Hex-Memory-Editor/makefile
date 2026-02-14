CC = gcc
CFLAGS  = -m32 -Wall -Wextra -g
all: task1 task4

task1: task1.c 
	$(CC) $(CFLAGS) task1.c -o task1

task4: task4.c
	gcc -m32 -fno-pie -fno-stack-protector -c task4.c -o task4.o

clean:
	rm -f task1 task4
