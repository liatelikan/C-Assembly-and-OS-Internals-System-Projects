CC=gcc
CFLAGS=-m32 -Wall -Wextra
LD=ld

TARGET=loader
OBJS=loader.o startup.o start.o

all: $(TARGET)

loader.o: loader.c
	$(CC) $(CFLAGS) -c loader.c -o loader.o

startup.o: startup.s
	nasm -f elf32 startup.s -o startup.o

start.o: start.s
	nasm -f elf32 start.s -o start.o

$(TARGET): $(OBJS) linking_script
	$(LD) -o $(TARGET) $(OBJS) -L/usr/lib32 -lc -T linking_script -dynamic-linker /lib32/ld-linux.so.2

clean:
	rm -f $(TARGET) *.o

.PHONY: all clean