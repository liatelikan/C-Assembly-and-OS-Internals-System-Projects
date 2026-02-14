#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <elf.h>
#include <string.h>

#define MAX_FILES 2

typedef struct {
    char filename[100];
    int fd;
    void *map_start; /* the beginning of the memory mapped file */
    off_t size;
    int in_use;      /* Flag if the slot is active */
} elf_handle;

int debug_mode = 0;
elf_handle open_files[MAX_FILES]; /* Array-up to 2 open files */

void init_handles() {
    for (int i = 0; i < MAX_FILES; i++) {
        open_files[i].fd = -1;
        open_files[i].map_start = NULL;
        open_files[i].in_use = 0;
    }
}

void close_handle(int index) {
    if (open_files[index].in_use) {
        munmap(open_files[index].map_start, open_files[index].size);
        close(open_files[index].fd);
        open_files[index].fd = -1;
        open_files[index].in_use = 0;
        printf("Closed file: %s\n", open_files[index].filename);
    }
}

void toggle_debug_mode();
void examine_elf_file();
void print_section_names();
void print_symbols();
void print_relocations();
void check_files_merge();
void merge_elf_files();
void quit_program();

struct fun_desc {
    char *name;
    void (*fun)();
};

struct fun_desc menu[] = { 
    { "Toggle Debug Mode", toggle_debug_mode }, 
    { "Examine ELF File", examine_elf_file }, 
    { "Print Section Names", print_section_names },
    { "Print Symbols", print_symbols },           
    { "Print Relocations", print_relocations },    
    { "Check Files for Merge", check_files_merge },
    { "Merge ELF Files", merge_elf_files },
    { "Quit", quit_program }, 
    { NULL, NULL } 
};

void toggle_debug_mode() {
    debug_mode = !debug_mode;
    printf("Debug flag now %s\n", debug_mode ? "on" : "off");
}

void examine_elf_file() {
    char filename[100];
    printf("Enter file name: ");
    if (scanf("%99s", filename) != 1) return;

    /* Find a free slot*/
    int slot = -1;
    for (int i = 0; i < MAX_FILES; i++) {
        if (!open_files[i].in_use) {
            slot = i;
            break;
        }
    }

    if (slot == -1) { /* If both full, error*/
        printf("Error: Max number of files (%d) already open.\n", MAX_FILES);
        return;
    }

    int fd = open(filename, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return;
    }

    /* Get file size for mmap */
    struct stat st;
    if (fstat(fd, &st) != 0) { 
        perror("fstat");
        close(fd);
        return;
    }

    void *map = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return;
    }

    /* Cast to Elf32_Ehdr to inspect header */
    Elf32_Ehdr *header = (Elf32_Ehdr *)map;

    /* Check Magic Numbers*/
    if (header->e_ident[EI_MAG0] != ELFMAG0 ||
        header->e_ident[EI_MAG1] != ELFMAG1 ||
        header->e_ident[EI_MAG2] != ELFMAG2 ||
        header->e_ident[EI_MAG3] != ELFMAG3) {
        
        printf("Error: Not a valid ELF file.\n");
        munmap(map, st.st_size);
        close(fd);
        return;
    }

    /* Save to state */
    open_files[slot].fd = fd;
    open_files[slot].map_start = map;
    open_files[slot].size = st.st_size;
    open_files[slot].in_use = 1;
    strncpy(open_files[slot].filename, filename, 99);

    printf("Bytes 1,2,3 of magic number (in ASCII): %c %c %c\n", 
           header->e_ident[1], header->e_ident[2], header->e_ident[3]);
    
    printf("Data Encoding: %s\n", header->e_ident[EI_DATA] == ELFDATA2LSB ? "2's complement, little endian" : "2's complement, big endian");
    printf("Entry point: 0x%x\n", header->e_ident[EI_DATA] == ELFDATA2LSB ? header->e_entry : __builtin_bswap32(header->e_entry)); 
    printf("Start of section headers: %d (bytes into file)\n", header->e_shoff);
    printf("Number of section headers: %d\n", header->e_shnum);
    printf("Size of section headers: %d (bytes)\n", header->e_shentsize);
    printf("Start of program headers: %d (bytes into file)\n", header->e_phoff);
    printf("Number of program headers: %d\n", header->e_phnum);
    printf("Size of program headers: %d (bytes)\n", header->e_phentsize);
}

void print_section_names() {
    int files_found = 0;
    
    for (int i = 0; i < MAX_FILES; i++) {
        if (!open_files[i].in_use) continue;
        files_found++;

        Elf32_Ehdr *header = (Elf32_Ehdr *)open_files[i].map_start;
        
        /*Find the Section Header Table */
        /* Header->e_shoff gives the offset in bytes from start of file */
        Elf32_Shdr *shdr_table = (Elf32_Shdr *)(open_files[i].map_start + header->e_shoff);

        /*Find the String Table for Section Names */
        /* Header->e_shstrndx is the index of the string table section header */
        if (header->e_shstrndx == SHN_UNDEF) {
            printf("File %s has no section header string table\n", open_files[i].filename);
            continue;
        }
        
        Elf32_Shdr *string_table_entry = &shdr_table[header->e_shstrndx];
        /* The actual strings are at offset sh_offset in the file */
        const char *string_table = (const char *)(open_files[i].map_start + string_table_entry->sh_offset);

        printf("File %s\n", open_files[i].filename);
        if (debug_mode) {
             printf("(Debug) Section Header Offset: %d, String Table Index: %d\n", 
                    header->e_shoff, header->e_shstrndx);
        }

        for (int j = 0; j < header->e_shnum; j++) {
            Elf32_Shdr *entry = &shdr_table[j];
            
            const char *name = string_table + entry->sh_name;

            printf("[%2d] %-20s %08x %06x %06x %02x\n", 
                   j, 
                   name, 
                   entry->sh_addr, 
                   entry->sh_offset, 
                   entry->sh_size, 
                   entry->sh_type);
            
            if (debug_mode) {
                printf("\t(Debug) Name Offset: %d\n", entry->sh_name);
            }
        }
        printf("\n");
    }

    if (files_found == 0) {
        printf("No ELF files currently mapped.\n");
    }
}

const char* get_section_name(Elf32_Ehdr *header, Elf32_Shdr *shdr_table, int section_index) {
    if (section_index == SHN_UNDEF) return "UND";
    if (section_index == SHN_ABS)   return "ABS";
    if (section_index == SHN_COMMON) return "COM";
    
    // Get the Section Header String Table
    Elf32_Shdr *shstrtab_entry = &shdr_table[header->e_shstrndx];
    const char *shstrtab = (const char *)((char *)header + shstrtab_entry->sh_offset);
    // Get the name from the table
    return shstrtab + shdr_table[section_index].sh_name;
}

void print_symbols() {
    for (int i = 0; i < MAX_FILES; i++) {
        if (!open_files[i].in_use) continue;
        
        Elf32_Ehdr *header = (Elf32_Ehdr *)open_files[i].map_start;
        Elf32_Shdr *shdr_table = (Elf32_Shdr *)(open_files[i].map_start + header->e_shoff);
        
        printf("File %s\n", open_files[i].filename);

        for (int j = 0; j < header->e_shnum; j++) {
            if (shdr_table[j].sh_type == SHT_SYMTAB || shdr_table[j].sh_type == SHT_DYNSYM) {
                
                /* Found a symbol table. Now find its associated string table. */
                /* sh_link in a Symbol Table holds the index of the associated String Table */
                int strtab_index = shdr_table[j].sh_link;
                if (strtab_index >= header->e_shnum) continue; // Safety check

                Elf32_Shdr *strtab_entry = &shdr_table[strtab_index];
                const char *strtab = (const char *)(open_files[i].map_start + strtab_entry->sh_offset);
                
                /* Pointer to the array of symbols */
                Elf32_Sym *symtab = (Elf32_Sym *)(open_files[i].map_start + shdr_table[j].sh_offset);
            
                int num_syms = shdr_table[j].sh_size / sizeof(Elf32_Sym);

                if (debug_mode) {
                    printf("(Debug) Symbol Table index: %d, Size: %d, Num Syms: %d\n", 
                           j, shdr_table[j].sh_size, num_syms);
                }

                for (int k = 0; k < num_syms; k++) {
                    Elf32_Sym *sym = &symtab[k];
                    const char *sym_name = strtab + sym->st_name;
                    
                    /* Get Section Name where symbol is defined */
                    /* sym->st_shndx is the index of the section header */
                    const char *sec_name = get_section_name(header, shdr_table, sym->st_shndx);
                    printf("[%2d] %08x %5d %-10s %s\n", 
                           k, 
                           sym->st_value, 
                           sym->st_shndx, 
                           sec_name, 
                           sym_name);
                }
            }
        }
        printf("\n");
    }
}

void print_relocations() {
    for (int i = 0; i < MAX_FILES; i++) {
        if (!open_files[i].in_use) continue;
        
        printf("File %s\n", open_files[i].filename);
        
        Elf32_Ehdr *header = (Elf32_Ehdr *)open_files[i].map_start;
        Elf32_Shdr *shdr_table = (Elf32_Shdr *)(open_files[i].map_start + header->e_shoff);
        
        for (int j = 0; j < header->e_shnum; j++) {
            if (shdr_table[j].sh_type == SHT_REL) {
                
                /* after found Relocation Table- need associated Symbol Table. */
                int symtab_index = shdr_table[j].sh_link; /* sh_link in SHT_REL points to the relevant SHT_SYMTAB */
                Elf32_Shdr *symtab_shdr = &shdr_table[symtab_index];
                Elf32_Sym *symtab = (Elf32_Sym *)(open_files[i].map_start + symtab_shdr->sh_offset);
                
                int strtab_index = symtab_shdr->sh_link; /* That Symbol Table needs its associated String Table for names */
                Elf32_Shdr *strtab_shdr = &shdr_table[strtab_index];
                const char *strtab = (const char *)(open_files[i].map_start + strtab_shdr->sh_offset);
            
                Elf32_Rel *rel_table = (Elf32_Rel *)(open_files[i].map_start + shdr_table[j].sh_offset);
                int num_rels = shdr_table[j].sh_size / sizeof(Elf32_Rel);
                
                if (debug_mode) {
                    printf("(Debug) Relocation Section %d has %d entries\n", j, num_rels);
                }

                printf("Relocation section '%s' at offset 0x%x contains %d entries:\n", 
                       get_section_name(header, shdr_table, j), 
                       shdr_table[j].sh_offset, 
                       num_rels);
                printf(" Offset     Info    Type            Sym.Value  Sym.Name\n");

                for (int k = 0; k < num_rels; k++) {
                    Elf32_Rel *rel = &rel_table[k];
                    int sym_idx = ELF32_R_SYM(rel->r_info);
                    int type = ELF32_R_TYPE(rel->r_info);
                         
                    Elf32_Sym *sym = &symtab[sym_idx]; /* Get Sym Info */
                    const char *sym_name = (sym->st_name == 0) ? "" : (strtab + sym->st_name);
                    
                    if (sym_name[0] == '\0' && sym->st_shndx != SHN_UNDEF) {
                        sym_name = get_section_name(header, shdr_table, sym->st_shndx);
                    }
                    printf("%08x  %08x   %-10d %08x   %s\n", 
                           rel->r_offset, 
                           rel->r_info, 
                           type,
                           sym->st_value, 
                           sym_name);
                }
                printf("\n");
            }
        }
    }
}


Elf32_Sym* find_symbol(int file_index, const char *name) { //help function
    Elf32_Ehdr *header = (Elf32_Ehdr *)open_files[file_index].map_start;
    Elf32_Shdr *shdr_table = (Elf32_Shdr *)(open_files[file_index].map_start + header->e_shoff);

    for (int i = 0; i < header->e_shnum; i++) {
        if (shdr_table[i].sh_type == SHT_SYMTAB) {
            Elf32_Sym *symtab = (Elf32_Sym *)(open_files[file_index].map_start + shdr_table[i].sh_offset);
            int num_syms = shdr_table[i].sh_size / sizeof(Elf32_Sym);
            
            int strtab_index = shdr_table[i].sh_link;
            const char *strtab = (const char *)(open_files[file_index].map_start + shdr_table[strtab_index].sh_offset);

            for (int j = 1; j < num_syms; j++) {
                const char *sym_name = strtab + symtab[j].st_name;
                if (strcmp(name, sym_name) == 0) { /* skip dummy symbol 0 */
                    return &symtab[j];
                }
            }
        }
    }
    return NULL;
}

void check_files_merge() {
    if (!open_files[0].in_use || !open_files[1].in_use) {
        printf("Error: Two ELF files must be open to check merge.\n");
        return;
    }

    printf("Checking for merge issues...\n");
    int issues_found = 0;
    for (int i = 0; i < 2; i++) {
        int current = i;
        int other = (i + 1) % 2;

        Elf32_Ehdr *header = (Elf32_Ehdr *)open_files[current].map_start;
        Elf32_Shdr *shdr_table = (Elf32_Shdr *)(open_files[current].map_start + header->e_shoff);

        /* Find Symbol Table */
        for (int s = 0; s < header->e_shnum; s++) {
            if (shdr_table[s].sh_type == SHT_SYMTAB) {
                Elf32_Sym *symtab = (Elf32_Sym *)(open_files[current].map_start + shdr_table[s].sh_offset);
                int num_syms = shdr_table[s].sh_size / sizeof(Elf32_Sym);
                
                int strtab_index = shdr_table[s].sh_link;
                const char *strtab = (const char *)(open_files[current].map_start + shdr_table[strtab_index].sh_offset);

                for (int j = 1; j < num_syms; j++) {
                    Elf32_Sym *sym = &symtab[j];
                    const char *name = strtab + sym->st_name;
                    if (name[0] == '\0') continue; /* Ignore local symbols or empty names */
                    Elf32_Sym *other_sym = find_symbol(other, name); 

                    if (sym->st_shndx == SHN_UNDEF) { /* Case 1: Undefined in Current */                       
                        /* Error if: Not found in Other OR Found but also Undefined in Other */
                        if (other_sym == NULL || other_sym->st_shndx == SHN_UNDEF) {
                            printf("Symbol %s undefined\n", name);
                            issues_found++;
                        }
                    } else { /* Case 2: Defined in Current */
                        /* Error if: Also Defined in Other */
                        if (other_sym != NULL && other_sym->st_shndx != SHN_UNDEF) {
                            printf("Symbol %s multiply defined\n", name);
                            issues_found++;
                        }
                    }
                }
            }
        }
    }
    if (issues_found == 0) {
        printf("No merge issues found.\n");
    }
}

void merge_elf_files() {
    if (!open_files[0].in_use || !open_files[1].in_use) {
        printf("Error: Two ELF files must be open to merge.\n");
        return;
    }
    printf("Merging files into 'out.ro'...\n");
    int out_fd = open("out.ro", O_CREAT | O_TRUNC | O_RDWR, 0644); // open for read/write
    if (out_fd < 0) {
        perror("open out.ro");
        return;
    }

    /* Pointers to input files */
    Elf32_Ehdr *ehdr1 = (Elf32_Ehdr *)open_files[0].map_start;
    Elf32_Shdr *shdr1_table = (Elf32_Shdr *)(open_files[0].map_start + ehdr1->e_shoff);
    
    Elf32_Ehdr *ehdr2 = (Elf32_Ehdr *)open_files[1].map_start;
    Elf32_Shdr *shdr2_table = (Elf32_Shdr *)(open_files[1].map_start + ehdr2->e_shoff);

    /* 2. Write ELF Header, First file header as default. */
    Elf32_Ehdr out_ehdr = *ehdr1; 
    if (write(out_fd, &out_ehdr, sizeof(Elf32_Ehdr)) != sizeof(Elf32_Ehdr)) {
        perror("write header");
        close(out_fd);
        return;
    }

    Elf32_Shdr *new_shdrs = malloc(sizeof(Elf32_Shdr) * ehdr1->e_shnum); //buffer to hold the new section headers.
    int current_offset = sizeof(Elf32_Ehdr); // Start after ELF header

    for (int i = 0; i < ehdr1->e_shnum; i++) {
        new_shdrs[i] = shdr1_table[i]; // init the section header with file 1
        
        if (i == 0) {
            new_shdrs[i].sh_offset = 0; //if null section
            continue;
        }

        const char *name = get_section_name(ehdr1, shdr1_table, i);
        int is_mergeable = (strcmp(name, ".text") == 0 || 
                            strcmp(name, ".data") == 0 || 
                            strcmp(name, ".rodata") == 0);

        if (is_mergeable) {
            /* Write File 1's part */
            if (write(out_fd, open_files[0].map_start + shdr1_table[i].sh_offset, shdr1_table[i].sh_size) != shdr1_table[i].sh_size) {
                perror("write section f1");
            }

            Elf32_Shdr *shdr2 = NULL;
            for (int j = 0; j < ehdr2->e_shnum; j++) { //find matching section in file 2
                const char *name2 = get_section_name(ehdr2, shdr2_table, j);
                if (strcmp(name, name2) == 0) {
                    shdr2 = &shdr2_table[j];
                    break;
                }
            }

            if (shdr2) {
                /* Write File 2's part */
                if (write(out_fd, open_files[1].map_start + shdr2->sh_offset, shdr2->sh_size) != shdr2->sh_size) {
                    perror("write section f2");
                }
                new_shdrs[i].sh_size += shdr2->sh_size; //update size= size1 + size2
            }
        } else {
            /*just copy File 1*/
            if (write(out_fd, open_files[0].map_start + shdr1_table[i].sh_offset, shdr1_table[i].sh_size) != shdr1_table[i].sh_size) {
                 perror("write section copy");
            }
        }
        new_shdrs[i].sh_offset = current_offset; //update offset
        current_offset += new_shdrs[i].sh_size;
    }

    /* Write the Section Header Table */
    int sh_table_offset = current_offset;
    if (write(out_fd, new_shdrs, sizeof(Elf32_Shdr) * ehdr1->e_shnum) != sizeof(Elf32_Shdr) * ehdr1->e_shnum) {
        perror("write section headers");
    }

    /*Update the ELF Header e_shoff */
    lseek(out_fd, 0, SEEK_SET); // Seek to beginning
    out_ehdr.e_shoff = sh_table_offset;
    write(out_fd, &out_ehdr, sizeof(Elf32_Ehdr));

    free(new_shdrs);
    close(out_fd);
    printf("Merge done. Created 'out.ro'.\n");
}

void quit_program() {
    for (int i = 0; i < MAX_FILES; i++) {
        close_handle(i);
    }
    printf("Exiting...\n");
    exit(0);
}

int main(int argc, char **argv) {
    init_handles();
    int choice;
    int bounds = 0;
    while(menu[bounds].name) bounds++;
    
    while(1) {
        printf("Choose action:\n");
        for(int i = 0; i < bounds; i++)
            printf("%d-%s\n", i, menu[i].name);
        
        printf("> ");
        if(scanf("%d", &choice) != 1) break;

        if (choice >= 0 && choice < bounds)
            menu[choice].fun();
        else
            printf("Invalid choice\n");
    }
    return 0;
}