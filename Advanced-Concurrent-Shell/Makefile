
CC=gcc
CFLAGS=-Wall
all: myshell mypipeline 

myshell: myshell.o LineParser.o 
	$(CC) $(CFLAGS) -o myshell myshell.o LineParser.o 

mypipe: mypipeline.o
	$(CC) $(CFLAGS) -o mypipeline mypipeline.o
	

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f *.o myshell mypipeline 
