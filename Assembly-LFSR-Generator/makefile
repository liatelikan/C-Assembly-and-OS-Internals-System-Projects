multi: multi.o
	gcc -m32 -no-pie -z noexecstack multi.o -o multi

multi.o: multi.s
	nasm -f elf32 multi.s -o multi.o

clean:
	rm -f multi multi.o
