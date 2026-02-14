section .data
    newline db 10
    buf     db 0
    InFile  dd 0      ; default stdin (0)
    OutFile dd 1      ; default stdout (1)

section .text
global main           
extern strlen

main:
    ; setup for the stack
    mov     edi, [esp]    ; edi = argc
    mov     esi, esp      
    add     esi, 4        ; esi = pointer to argv[0]

args_loop:
    cmp     edi, 0        ; checking if argc == 0
    je      encoding

    mov     ebx, [esi]    ; Get string pointer
    
    ; save registers before calling c function
    push    edi           ; loop counter
    push    esi           ; argv pointer
    
    push    ebx           ; push argument for strlen
    call    strlen
    add     esp, 4        
    
    mov     edx, eax      
    
    pop     esi           ; restore argv pointer
    pop     edi           ; loop counter

    ; print the argument
    mov     eax, 4        ; sys_write
    mov     ebx, 2        ; stderr
    mov     ecx, [esi]    ; buffer (current string)
    int     0x80
    
    ; Print newline
    mov     eax, 4        ; sys_write
    mov     ebx, 2        ; stderr
    mov     ecx, newline  
    mov     edx, 1        ; length
    int     0x80
    
    mov     ebx, [esi]    ; reload pointer to check flags
    mov     ax, [ebx]     ; load first 2 bytes
    
    cmp     ax, 0x692d    ; "-i"
    je      handle_i
    cmp     ax, 0x6f2d    ; "-o"
    je      handle_o
    jmp     next_arg

handle_i:
    add     ebx, 2        ; skip -i
    mov     eax, 5        ; sys_open
    mov     ecx, 0        ; O_RDONLY
    mov     edx, 0        
    int     0x80
    mov     [InFile], eax ; update InFile
    jmp     next_arg

handle_o:
    add     ebx, 2        ; skip -o
    mov     eax, 5        ; sys_open
    mov     ecx, 65       ; 64 O_CREAT + 1 O_WRONLY
    mov     edx, 0644o    
    int     0x80
    mov     [OutFile], eax ; update OutFile
    jmp     next_arg

next_arg:
    add     esi, 4        ; next argv pointer
    dec     edi           ; argc-1 (counter)
    jmp     args_loop

encoding:
    mov     eax, 3          ; sys_read
    mov     ebx, [InFile]   
    mov     ecx, buf
    mov     edx, 1
    int     0x80       ;Returns number of bytes read in eax

    cmp     eax, 0          ; Check EOF
    jle     exit_program    

    mov     al, [buf]
    cmp     al, 'A'
    jl      write_char
    cmp     al, 'Z'
    jg      write_char
    add     al, 3
    cmp     al, 'Z'         
    jle     save_char       
    sub     al, 26

    save_char:
    mov     [buf], al

write_char:
    mov     eax, 4          ; sys_write
    mov     ebx, [OutFile]  
    mov     ecx, buf
    mov     edx, 1
    int     0x80
    jmp     encoding        

exit_program:
    mov     eax, 1          ; sys_exit
    xor     ebx, ebx        ; return 0
    int     0x80

; Prevent executable stack warning
section .note.GNU-stack noalloc noexec nowrite progbits