CC = gcc
AS = nasm
LD = ld
CFLAGS = -m32 -Wall -ansi -c -nostdlib -fno-stack-protector
LDFLAGS = -m elf_i386

OBJS = main.o Util.o start.o

task2: $(OBJS)
	$(LD) $(LDFLAGS) $(OBJS) -o task2

main.o: main.c Util.h
	$(CC) $(CFLAGS) main.c -o main.o

Util.o: Util.c Util.h
	$(CC) $(CFLAGS) Util.c -o Util.o

start.o: start.s
	$(AS) -f elf32 start.s -o start.o

clean:
	rm -f task2 $(OBJS)
