#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct virus {
    unsigned short SigSize;
    char virusName[16];
    unsigned char* sig;
} virus;

typedef struct link link;

struct link {
    link *nextVirus;
    virus *vir;
};
link* SignaturesList = NULL;

virus* readSignature(FILE* input) { // auxiliary function
    virus* v = (virus*) malloc(sizeof(virus));
    if (!v) return NULL; // Malloc fail
    if (fread(v, 1, 18, input) != 18) {
        free(v); // if read fails
        return NULL;
    }
    v->sig = (unsigned char*) malloc(v->SigSize); 
    if (!v->sig) {
        free(v); // if malloc fails
        return NULL;
    }
    if (fread(v->sig, 1, v->SigSize, input) != v->SigSize) {
        free(v->sig); 
        free(v);
        return NULL;
    }
    return v;
}

void printSignature(virus* v, FILE* output) { // auxiliary function
    if (!v) return;

    fprintf(output, "Virus name: %s\n", v->virusName);
    fprintf(output, "Virus size: %d\n", v->SigSize);
    fprintf(output, "signature:\n");

    for (int i = 0; i < v->SigSize; i++) {
        fprintf(output, "%02X ", v->sig[i]); // print in hex padded with 0
    }
    fprintf(output, "\n\n");
}

void list_print(link *virus_list, FILE* output) {
    link* curr = virus_list;
    while (curr != NULL) {
        printSignature(curr->vir, output);
        curr = curr->nextVirus;
    }
}


link* list_append(link* virus_list, virus* data) { //Adding at the beginning of the list
    link* newLink = (link*) malloc(sizeof(link));
    if (!newLink) {
        printf("Memory allocation failed for new link.\n");
        return virus_list;
    }
    
    newLink->vir = data;
    newLink->nextVirus = virus_list; 
    return newLink; 
}


void list_free(link *virus_list) {
    link* curr = virus_list;
    while (curr != NULL) {
        link* next = curr->nextVirus;
        free(curr->vir->sig);
        free(curr->vir);
        free(curr);       
        curr = next;
    }
}

void load_signatures() {
    char filename[100];
    printf("Enter signature file name: ");
    if (fgets(filename, sizeof(filename), stdin)) {
        filename[strcspn(filename, "\n")] = 0; 
        
        FILE* file = fopen(filename, "rb");
        if (!file) {
            printf("Error opening file.\n");
            return;
        }

        char magic[4]; // check 4 bytes for magic number
        if (fread(magic, 1, 4, file) != 4) {
            printf("Error reading magic number.\n");
            fclose(file);
            return;
        }
        if (memcmp(magic, "VIRL", 4) != 0 && memcmp(magic, "VIRB", 4) != 0) {
            printf("Error: Invalid magic number. Expected VIRL or VIRB.\n");
            fclose(file);
            return;
        }
        if (SignaturesList != NULL) {
            list_free(SignaturesList); 
            SignaturesList = NULL;
        }

        virus* v;
        while ((v = readSignature(file)) != NULL) {
            SignaturesList = list_append(SignaturesList, v);
        }
        fclose(file);
        printf("Signatures loaded successfully.\n");
    }
}

void print_signatures() {
    if (SignaturesList == NULL) {
        printf("No signatures\n");
        return;
    }
    
    list_print(SignaturesList, stdout);
}

#define BUFFER_SIZE 10240

void detect_viruses() {
        if (SignaturesList == NULL) {
        printf("Error: No signatures loaded. Please run Option 1 first.\n");
        return;
    }

    char filename[100];
    printf("Enter suspected file name to scan: ");
    if (!fgets(filename, sizeof(filename), stdin)) return;
    filename[strcspn(filename, "\n")] = 0; 

    FILE* file = fopen(filename, "rb");
    if (!file) {
        printf("Error: Could not open file '%s'.\n", filename);
        return;
    }

    unsigned char buffer[BUFFER_SIZE];
    size_t bytes_read;
    bytes_read = fread(buffer, 1, BUFFER_SIZE, file); 
    fclose(file); 
    printf("\nScanning file '%s'...\n", filename);
    link* curr_link = SignaturesList;
    int viruses = 0; 

    while (curr_link != NULL) {
        virus* v = curr_link->vir;
        if (v->SigSize > bytes_read) {
            curr_link = curr_link->nextVirus;
            continue;
        }

        for (size_t i = 0; i <= bytes_read - v->SigSize; i++) {
            if (memcmp(buffer + i, v->sig, v->SigSize) == 0) {
                viruses = 1; // viruses detected 
                printf("--- VIRUS DETECTED ---\n");
                printf("Starting byte location: %zu\n", i);
                printf("Virus Name: %s\n", v->virusName);
                printf("Signature Size: %d\n", v->SigSize);
                printf("----------------------\n");
            }
        }
        
        curr_link = curr_link->nextVirus;
    }
    if (!viruses) {
        printf("No viruses detected in the file.\n");
    }
    printf("Scan is done.\n");
}

void fix_file() {
    printf("Not implemented yet\n");
}

void ai_analysis() {
    printf("Not implemented yet\n");
}

int main() {
    char input[100];
    int choice;

    while (1) {
        printf("1) Load signatures\n");
        printf("2) Print signatures\n");
        printf("3) Detect viruses\n");
        printf("4) Fix file\n");
        printf("5) AI analysis of file\n");
        printf("6) Quit\n");
        printf("Select one of the above options:\n");

        if (!fgets(input, sizeof(input), stdin))
            continue;

        if (sscanf(input, "%d", &choice) != 1)
            continue;

        switch (choice) {
            case 1:
                load_signatures();
                break;
            case 2:
                print_signatures();
                break;
            case 3:
                detect_viruses();
                break;
            case 4:
                fix_file();
                break;
            case 5:
                ai_analysis();
                break;
            case 6:
                list_free(SignaturesList);
                exit(0);
            default:
                printf("Invalid option\n");
        }
    }

    return 0;
}

