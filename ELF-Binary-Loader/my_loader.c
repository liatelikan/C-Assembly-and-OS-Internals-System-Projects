#include <stdio.h>
#include <unistd.h>
#include <elf.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <fcntl.h>

#ifndef MAP_FIXED
#define MAP_FIXED 0x10
#endif

extern int startup(int argc, char **argv, void (*start)());

int foreach_phdr(void *map_start, void (*func)(Elf32_Phdr *, int), int arg) {
    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)map_start; 
    if (strncmp((char*)ehdr->e_ident, ELFMAG, SELFMAG) != 0) {
        fprintf(stderr, "Error: Not an ELF file\n");
        return -1;
    }
    Elf32_Phdr *phdr_table = (Elf32_Phdr *)((char *)map_start + ehdr->e_phoff);
    for (int i = 0; i < ehdr->e_phnum; i++) { // Iterate over program segments
        func(&phdr_table[i], arg);
    }
    return 0;
}

char* get_type_name(int type) {
    switch (type) {
        case PT_NULL: return "NULL";
        case PT_LOAD: return "LOAD";
        case PT_DYNAMIC: return "DYNAMIC";
        case PT_INTERP: return "INTERP";
        case PT_NOTE: return "NOTE";
        case PT_SHLIB: return "SHLIB";
        case PT_PHDR: return "PHDR";
        default: return "UNKNOWN";
    }
}

void get_flags_str(int flags, char *buf) { 
    buf[0] = (flags & PF_R) ? 'R' : ' ';
    buf[1] = (flags & PF_W) ? 'W' : ' ';
    buf[2] = (flags & PF_X) ? 'E' : ' '; 
    buf[3] = '\0';
}

void print_phdr_info(Elf32_Phdr *phdr, int arg) {
    char flags_fmt[4];
    char *type_name = get_type_name(phdr->p_type);
    get_flags_str(phdr->p_flags, flags_fmt);

    printf("%-8s 0x%06x 0x%08x 0x%08x 0x%05x 0x%05x %s 0x%x", 
        type_name, phdr->p_offset, phdr->p_vaddr, phdr->p_paddr,
        phdr->p_filesz, phdr->p_memsz, flags_fmt, phdr->p_align);

    int prot_flags = 0;
    if (phdr->p_flags & PF_R) prot_flags |= PROT_READ;
    if (phdr->p_flags & PF_W) prot_flags |= PROT_WRITE;
    if (phdr->p_flags & PF_X) prot_flags |= PROT_EXEC;

    int map_flags = MAP_PRIVATE | MAP_FIXED;
    printf("\t[ Prot: 0x%x (", prot_flags);
    if(prot_flags & PROT_READ) printf("R");
    if(prot_flags & PROT_WRITE) printf("W");
    if(prot_flags & PROT_EXEC) printf("X");
    printf(") Flags: 0x%x ]\n", map_flags);
}

void load_phdr(Elf32_Phdr *phdr, int fd) {
    if (phdr->p_type != PT_LOAD) {
        return;
    }

    int prot_flags = 0;
    if (phdr->p_flags & PF_R) prot_flags |= PROT_READ;
    if (phdr->p_flags & PF_W) prot_flags |= PROT_WRITE;
    if (phdr->p_flags & PF_X) prot_flags |= PROT_EXEC;

    int map_flags = MAP_PRIVATE | MAP_FIXED;

    // Align addresses and offsets to page boundaries 
    Elf32_Addr vaddr = phdr->p_vaddr & 0xfffff000;
    Elf32_Off offset = phdr->p_offset & 0xfffff000;
    Elf32_Addr padding = phdr->p_vaddr & 0xfff;
    size_t length = phdr->p_memsz + padding;

    void *map = mmap((void *)vaddr, length, prot_flags, map_flags, fd, offset);
    if (map == MAP_FAILED) {
        perror("mmap failed");
        exit(1);
    }
    
    print_phdr_info(phdr, fd);
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Usage: %s <elf_file> <args...>\n", argv[0]);
        return 1;
    }

    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    struct stat st;
    if (fstat(fd, &st) != 0) {
        perror("fstat");
        close(fd);
        return 1;
    }

    void *map_start = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map_start == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    printf("Type     Offset   VirtAddr   PhysAddr   FileSiz MemSiz  Flg Align\n");
    foreach_phdr(map_start, load_phdr, fd);

    if (foreach_phdr(map_start, load_phdr, fd) == -1) { // if not ELF clean and exit
        munmap(map_start, st.st_size);
        close(fd);
        return 1; 
    }

    Elf32_Ehdr *ehdr = (Elf32_Ehdr *)map_start; 
    printf("\nStarting program at entry point: 0x%x\n", ehdr->e_entry);

    startup(argc-1, argv+1, (void *)(ehdr->e_entry)); // Skip argv[0] the loader
    munmap(map_start, st.st_size); 
    
    return 0;
}