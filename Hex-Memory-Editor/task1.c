#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MEM_BUF_SIZE 10000
static char* hex_formats[] = {"%#hhx\n", "%#hx\n", "No such unit", "%#x\n"};
static char* dec_formats[] = {"%#hhd\n", "%#hd\n", "No such unit", "%#d\n"};


/* global state */
char  debug_mode   = 0;
char  file_name[128] = {0};
int   unit_size    = 1;          /* 1,2,4 only */
unsigned char mem_buf[MEM_BUF_SIZE];
size_t mem_count   = 0;          /* #units currently loaded */
int   display_mode = 0;          /* for task 1b – hex=0 / dec=1 */

/* helpers */
void safe_fgets(char *dst, size_t n)
{
    if (!fgets(dst, (int)n, stdin)) {
        perror("fgets");
        exit(1);
    }
}

/* menu functions */
void toggle_debug()
{
    debug_mode = !debug_mode;
    fprintf(stderr, "Debug flag now %s\n", debug_mode ? "on" : "off");
}

void set_file_name()
{
    char line[256];
    printf("Enter file name: ");
    safe_fgets(line, sizeof(line));
    line[strcspn(line, "\n")] = '\0';      /* strip newline */
    strncpy(file_name, line, sizeof(file_name) - 1);

    if (debug_mode)
        fprintf(stderr, "Debug: file name set to '%s'\n", file_name);
}

void set_unit_size()
{
    char line[64];
    int s;
    printf("Enter unit size (1, 2, or 4): ");
    safe_fgets(line, sizeof(line));
    if (sscanf(line, "%d", &s) == 1 && (s == 1 || s == 2 || s == 4)) {
        unit_size = s;
        if (debug_mode)
            fprintf(stderr, "Debug: set size to %d\n", unit_size);
    } else {
        printf("Invalid unit size – must be 1/2/4. Keeping %d.\n", unit_size);
    }
}

/* stubs for later tasks */
void not_yet() { puts("Not implemented yet"); }

void quit_prog()
{
    if (debug_mode) fprintf(stderr, "quitting\n");
    exit(0);
}
/* Task-1a : Load Into Memory*/
void load_into_memory()
{
    if (file_name[0] == '\0') {          /* Check if file_name is empty*/
        puts("Error: file name is not set");
        return;
    }

    /* prompt & parse */
    printf("Please enter <location> <length>\n");
    char line[128];
    safe_fgets(line, sizeof(line));

    unsigned int location = 0;
    int length = 0;
    if (sscanf(line, "%x %d", &location, &length) != 2 || length <= 0) {
        puts("Error: invalid input");
        return;
    }

    if (debug_mode)
        fprintf(stderr,
            "Debug: filename=%s  location=0x%X  length=%d  unit_size=%d\n",
            file_name, location, length, unit_size);

    /* bounds check against buffer size */
    size_t bytes_to_read = (size_t)length * unit_size;
    if (bytes_to_read > MEM_BUF_SIZE) {
        puts("Error: requested chunk is too big for mem_buf");
        return;
    }

    /* open then seek then read */
    FILE *fp = fopen(file_name, "rb");   /* Open file_name for reading*/
    if (!fp) { perror("fopen"); return; }

    if (fseek(fp, (long)location, SEEK_SET) != 0) {  /*SEEK_SET Start counting from the beginning of the file*/
        perror("fseek"); fclose(fp); return;
    }

    size_t actually_read = fread(mem_buf, 1, bytes_to_read, fp);
    fclose(fp);

    /* bytes to units, updates the global variable */
    mem_count = actually_read / unit_size;

    printf("Loaded %zu units into memory\n", mem_count);
}
void toggle_display_mode()
{
    display_mode ^= 1;   /* flip 0 to 1 or 1 to 0 */

    if (display_mode)
        puts("Decimal display flag now on, decimal representation");
    else
        puts("Decimal display flag now off, hexadecimal representation");
}
void memory_display()
{
    /* Ask for addr (hex) and u (dec) */
    printf("Enter address and length\n");
    char line[128];
    safe_fgets(line, sizeof(line));

    unsigned int addr_input = 0;   /* hex */
    int u= 0;   /* dec  */
    if (sscanf(line, "%x %d", &addr_input, &u) != 2 || u <= 0) {
        puts("Error: invalid input");
        return;
    }

    /* Determine start pointer */
    unsigned char *start;
    if (addr_input == 0)
        start = mem_buf;  /* point to the internal mem_buf*/
    else
        start = (unsigned char *)addr_input;  /*absolute address */

    /* Choose format tables */
    const char *fmt = display_mode
                      ? dec_formats[unit_size - 1]
                      : hex_formats[unit_size - 1];

    /* Print u units */
    printf("%s\n", display_mode ? "Decimal" : "Hexadecimal");
    printf("=======\n");

    for (int i = 0; i < u; ++i, start += unit_size) {
        /* read up to 4 bytes safely */
        unsigned int val = 0;
        /*if start is an odd address trying to read a 4-byte integer directly can cause a crash because the data isn't "aligned."
        memcpy is safer*/
        memcpy(&val, start, unit_size); 
        printf(fmt, val);
    }
}
void save_into_file()
{
    if (file_name[0] == '\0') {
        puts("Error: file name is not set");
        return;
    }

    printf("Please enter <source-address> <target-location> <length>\n");

    char line[128];
    safe_fgets(line, sizeof(line));

    unsigned int source_addr = 0;
    unsigned int target_offset = 0;
    int length = 0;

    if (sscanf(line, "%x %x %d", &source_addr, &target_offset, &length) != 3 || length <= 0) {
        puts("Error: invalid input");
        return;
    }

    unsigned char *src = (source_addr == 0)
                         ? mem_buf
                         : (unsigned char *)source_addr;

    size_t bytes_to_write = length * unit_size;

    FILE *fp = fopen(file_name, "r+b"); /*read+binary mode*/
    if (!fp) {
        perror("fopen");
        return;
    }

    // Check file size
    fseek(fp, 0, SEEK_END); //jump to end
    long file_size = ftell(fp); //how many bytes from the start
    if ((long)target_offset >= file_size) {
        puts("Error: target offset exceeds file size");
        fclose(fp);
        return;
    }

    fseek(fp, (long)target_offset, SEEK_SET); //Jump to the target_offset- the location user entered
    size_t written = fwrite(src, 1, bytes_to_write, fp);
    fclose(fp);

    if (debug_mode) {
        fprintf(stderr,
            "Debug: wrote %zu bytes from address %p to offset 0x%X in file %s\n",
            written, (void*)src, target_offset, file_name);
    }
}
void modify_memory() {
    char input[128];
    unsigned int location;
    int val;

    printf("Please enter <location> <val>\n");
    fgets(input, sizeof(input), stdin);
    sscanf(input, "%x %x", &location, &val);
    if (sscanf(input, "%x %x", &location, &val) != 2) { return; }

    if (debug_mode) {
        fprintf(stderr, "Debug: location=0x%x, val=0x%x\n", location, val);
    }

    if (location + unit_size > sizeof(mem_buf)) {
        fprintf(stderr, "Error: location out of bounds\n");
        return;
    }

    memcpy(mem_buf + location, &val, unit_size);
}


/* menu */
typedef struct {
    const char *name;
    void (*func)();
} menu_entry;

menu_entry menu[] = {
    {"Toggle Debug Mode",  toggle_debug},
    {"Set File Name",      set_file_name},
    {"Set Unit Size",      set_unit_size},
    {"Load Into Memory",   load_into_memory},
    {"Toggle Display Mode",toggle_display_mode},
    {"Memory Display",     memory_display},
    {"Save Into File",     save_into_file},
    {"Memory Modify",      modify_memory},
    {"Quit",               quit_prog},
    {NULL,                 NULL}          /* terminator */
};

int main()
{
    char line[128];
    while (1) {
        if (debug_mode) {
            fprintf(stderr,
                    "DEBUG: unit_size=%d  file_name='%s'  mem_count=%zu\n",
                    unit_size, file_name, mem_count);
        }

        printf("Choose action:\n");
        for (int i = 0; menu[i].name; ++i)
            printf("%d-%s\n", i, menu[i].name);
        printf("Option: ");

        safe_fgets(line, sizeof(line));
        int choice = -1;
        if (sscanf(line, "%d", &choice) != 1) continue;

        if (choice >= 0 && menu[choice].name)
            menu[choice].func();
        else
            printf("Invalid option\n");
    }
}

