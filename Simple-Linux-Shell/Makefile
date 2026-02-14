
CC=gcc
CFLAGS=-Wall
all: myshell mypipe 

myshell: myshell.o LineParser.o 
	$(CC) $(CFLAGS) -o myshell myshell.o LineParser.o 

mypipe: mypipe.o
	$(CC) $(CFLAGS) -o mypipe mypipe.o

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f *.o myshell mypipe 
