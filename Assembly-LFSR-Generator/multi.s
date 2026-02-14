%define BUF_MAX 602

section .data
    fmt_hex    db "%02hhx",0     ; Lowercase hex output as required
    nl_empty   db 0              ; "" (lets puts add ONE newline)
    hex_bad_msg db "Illegal hex digit!",10,0
    
    ; LFSR variables:
    STATE      dw 0xACE1         ; 16-bit STATE (non-zero!)
    MASK       dw 0xB400         ; Fibonacci LFSR mask for 16 bits (taps: 15,13,12,10)

; Test structs for Part 1A and Part 2
x_struct:
    db 5                         ; Size (1 byte)
    db 0xaa, 0x01, 0x02, 0x44, 0x4f

y_struct:
    db 6                         ; Size (1 byte)
    db 0xaa, 0x01, 0x02, 0x03, 0x44, 0x4f

section .bss
    input_buf  resb BUF_MAX

section .text
    global  main, print_multi, getmulti, add_multi
    extern  printf, puts, fgets, strlen, malloc, free, stdin, time


;  help func: ascii to num value

hex2nib:
    cmp  al, '0'
    jl   .invalid
    cmp  al, '9'
    jle  .digit
    cmp  al, 'A'
    jl   .check_lower
    cmp  al, 'F'
    jle  .upper_letter
    cmp  al, 'a'
    jl   .invalid
    cmp  al, 'f'
    jle  .lower_letter
    jmp  .invalid
.invalid:
    push hex_bad_msg
    call printf
    add  esp, 4
    xor  al, al
    stc
    ret
.upper_letter:
    sub  al, 'A'
    add  al, 10
    clc
    ret
.lower_letter:
    sub  al, 'a'
    add  al, 10
    clc
    ret
.check_lower:
    jmp  .invalid
.digit:
    sub  al, '0'
    clc
    ret


;  print_multi(struct multi* p)

print_multi:
    push ebp
    mov  ebp, esp
    push ebx
    push esi
    push edi

    mov  esi, [ebp+8]           ; Get struct pointer
    test esi, esi
    jz   .pm_done
    movzx ebx, byte [esi]       ; Get size
    test ebx, ebx
    jz   .pm_done
    lea  edi, [esi+ebx]         ; Point to last byte of data
    
.pm_loop:
    test ebx, ebx
    jz   .pm_done

    movzx eax, byte [edi]
    push ebx
    push eax
    push fmt_hex
    call printf
    add  esp, 8
    pop  ebx

    dec  edi
    dec  ebx
    jmp  .pm_loop

.pm_done:
    push nl_empty
    call puts
    add  esp, 4

    pop  edi
    pop  esi
    pop  ebx
    pop  ebp
    ret


;  getmulti() -> EAX = pointer to freshly malloc'd struct multi

getmulti:
    push ebp
    mov  ebp, esp
    sub  esp, 12 ; Allocate space for local variables
    push ebx
    push esi
    push edi

    ; Read input
    push dword [stdin]
    push BUF_MAX
    push input_buf
    call fgets
    add  esp, 12 ; Clean up stack arguments
    test eax, eax ; Check if fgets returned NULL
    jz   .eof_ret_null

    ; Get string length and remove newline
    push input_buf
    call strlen
    add  esp, 4
    mov  ecx, eax ; Store length in ecx
    test ecx, ecx
    jz   .eof_ret_null

    ; Remove newline if present and replaces it with null (0)
    mov  esi, input_buf
    add  esi, ecx
    dec  esi
    cmp  byte [esi], 10
    jne  .no_newline
    mov  byte [esi], 0
    dec  ecx ; Decrement length count
.no_newline:

    ; First pass: validate all characters and count
    mov  esi, input_buf
    xor  ebx, ebx

.validate_loop:   ;ensure the input contains only valid hexadecimal digits
    cmp  ecx, 0
    je   .validate_done
    mov  al, [esi]
    call hex2nib ; Helper to check if char is 0-9, A-F
    jc   .eof_ret_null
    inc  ebx
    inc  esi
    dec  ecx
    cmp  ebx, 600 ; Check : limit to 600 digits
    ja   .eof_ret_null
    jmp  .validate_loop

.validate_done:
    test ebx, ebx
    jz   .eof_ret_null

    ; Calculate bytes needed :(num_digits + 1) / 2
    mov  eax, ebx
    add  eax, 1
    shr  eax, 1 ;/2
    mov  [ebp-4], eax
    mov  [ebp-8], ebx

    ; Allocate struct
    inc  eax
    push eax
    call malloc
    add  esp, 4
    test eax, eax
    jz   .eof_ret_null

    mov  edi, eax
    mov  bl, byte [ebp-4]
    mov  [eax], bl
    lea  eax, [edi+1]
    mov  [ebp-12], eax

    ; Initialize data area to zero
    mov  ecx, [ebp-4]
    mov  esi, [ebp-12]
.zero_loop:
    test ecx, ecx
    jz   .zero_done
    mov  byte [esi], 0
    inc  esi
    dec  ecx
    jmp  .zero_done

.zero_done:

    ; Process hex digits
    mov  esi, input_buf
    mov  ecx, [ebp-8]
    mov  edx, [ebp-12]

    mov  eax, [ebp-4]    ; Load Size
    dec  eax             ; Dec to get the 'Last Index'
    mov  edx, [ebp-12]   ; Start Address
    add  edx, eax        ; Add the index to the start address
    
    ; If odd number of digits, handle first one
    test ecx, 1     ; Check if digit count is odd - the simply way
    jz   .even_digits
    
    mov  al, [esi]   ; Read first digit
    call hex2nib
    mov  [edx], al   ; Store in the highest byte location
    
    dec  edx
    inc  esi
    dec  ecx
    
.even_digits:
    ; Now ECX is guaranteed to be even.       

.process_pairs:
    test ecx, ecx
    jz   .gm_done
    
    mov  al, [esi] ; Read first digit
    call hex2nib
    jc   .free_and_null
    shl  al, 4     ; Shift left by 4
    mov  bl, al
    
    inc  esi
    dec  ecx
    
    test ecx, ecx
    jz   .store_single
    
    mov  al, [esi]       ; Read second digit
    call hex2nib
    jc   .free_and_null
    or   bl, al         ; Combine them
    
    inc  esi
    dec  ecx

.store_single:
    mov  [edx], bl   ; Store byte at current end pointer
    dec  edx         ; Move pointer backwords
    jmp  .process_pairs

.gm_done:
    mov  eax, edi
    pop  edi
    pop  esi
    pop  ebx
    leave
    ret

.free_and_null:
    push edi
    call free
    add  esp, 4
.eof_ret_null:
    xor  eax, eax
    pop  edi
    pop  esi
    pop  ebx
    leave
    ret


;  MaxMin: Returns pointer to struct with higher length in EAX

MaxMin:
    push ecx
    movzx ecx, byte [eax] ;Move Zero-Extend
    cmp  cl, [ebx] ;Compare ECX with EBX
    jae  .done ;if EAX>EBX
    xchg eax, ebx ;if EAX<EBX
.done:
    pop  ecx
    ret


;  add_multi(struct multi *p, struct multi *q)

add_multi:
    push ebp
    mov  ebp, esp
    sub  esp, 12
    push ebx
    push esi
    push edi

    mov  eax, [ebp+8] ; Load first argument (pointer p) into EAX
    mov  ebx, [ebp+12] ;Load pointer q into EBX
    call MaxMin

    mov  esi, eax ;Pointer to Longer Struct
    mov  edi, ebx ;Shorter
    movzx ebx, byte [esi] ; Load length of Longer struct into EBX
    movzx ecx, byte [edi]
    mov  [ebp-8], ecx     ; Save Min Length to a local variable

    ; Allocate result struct
    mov  eax, ebx
    inc  eax ; for potential carry
    inc  eax ; the size byte itself
    push eax
    call malloc
    add  esp, 4 ;clean stack after malloc
    test eax, eax ; Check if malloc failed (null)
    jz   .ret_null

    mov  [ebp-4], eax
    mov  byte [eax], bl
    lea  edx, [eax+1] ;start of the data array in the Result

    lea  esi, [esi+1] ;data of Longer number
    lea  edi, [edi+1]
    xor  eax, eax ;clear for it later to store carry


.add_common:
    mov  ecx, [ebp-8]      
    test ecx, ecx       ; Check if counter is 0
    jle  .add_remaining

.common_loop:               
    movzx ebx, byte [esi] ; load byte from longer number
    add  ebx, eax         ; add carry
    movzx eax, byte [edi]
    add  ebx, eax
    mov  [edx], bl     ; Store the sum in the result
    shr  ebx, 8
    mov  eax, ebx      ; Update EAX with the new Carry

    ; Advance Pointers:
    inc  esi
    inc  edi
    inc  edx
    dec  ecx
    jnz  .common_loop      

.add_remaining:
    mov  ecx, [ebp-4]
    movzx ecx, byte [ecx]
    sub  ecx, [ebp-8]

.add_remaining_loop:
    test ecx, ecx
    jle  .add_final_carry
    
    movzx ebx, byte [esi]
    add  ebx, eax
    mov  [edx], bl
    shr  ebx, 8
    mov  eax, ebx

    inc  esi
    inc  edx
    dec  ecx
    jmp  .add_remaining_loop

.add_final_carry:
    test al, al
    jz   .no_final_carry
    mov  [edx], al
    mov  eax, [ebp-4]
    inc  byte [eax]
    jmp  .return_result
    
.no_final_carry:
    mov  eax, [ebp-4]
    
.return_result:
    pop  edi
    pop  esi
    pop  ebx
    leave
    ret

.ret_null:
    xor  eax, eax ; Set Return Value to 0 (NULL)
    pop  edi
    pop  esi
    pop  ebx
    leave
    ret


; rand_num() : next random 16-bit number from LFSR

rand_num:
    push ebx
    push edx
    
    ; Load current state
    mov  ax, [STATE]            
    mov  bx, [MASK]             
    
    ; Get relevant bits using mask(bx), "taps" (bits 15, 13, 12, 10)
    and  bx, ax                 ; bx will have zeros everywhere except at taps

    ; Compute parity of relevant bits
    mov  dx, bx
    xor  bx, bx                 ; init counter
    
.parity_loop:
    test dx, dx
    jz   .parity_done
    test dx, 1
    jz   .no_bit                ; If 0, skip increment
    inc  bx                     ; count bits
.no_bit:
    shr  dx, 1
    jmp  .parity_loop
    
.parity_done:
    and  bx, 1                ; parity:check LSB to determine odd or even
    
    ; Shift STATE right and set MSB based on parity
    mov  ax, [STATE]
    shr  ax, 1     
    test bx, bx
    jz   .no_msb_set            ; even
    or   ax, 0x8000             ; insert 1 to MSB if odd
    
.no_msb_set:
    mov  [STATE], ax            ; Save the new state back to memory
    
    pop  edx
    pop  ebx
    ret


; PRmulti() = pointer to new struct multi with random data


PRmulti:
    push ebp
    mov  ebp, esp
    sub  esp, 8 ; Allocate 8 bytes on the stack for length,counter
    push ebx
    push esi
    push edi
    
    ; Generate length (1-255 bytes)
.gen_length:
    call rand_num               
    mov  bl, al                 ; 8 loewst bit as length
    test bl, bl                 
    jz   .gen_length
    
    ; Limit to reasonable size (max 64 bytes for practical purposes)
    and  bl, 0x3F               ; Apply mask 00111111. Limits value to 0-63,prevents allocating huge arrays
    test bl, bl
    jz   .set_min_length
    jmp  .length_ok
.set_min_length:
    mov  bl, 1                  ; Force length to 1 byte
    
.length_ok:
    mov  [ebp-4], bl            ; save len
    
    ; Allocate struct (size + 1 for the length byte)
    movzx eax, bl
    inc  eax                    ; +1 for len
    push eax
    call malloc
    add  esp, 4
    test eax, eax
    jz   .fail
    
    mov  esi, eax               ; Save the pointer to the new struct
    mov  bl, [ebp-4]
    mov  [esi], bl              ; save len
    
    ; Fill with random data
    lea  edi, [esi+1]           ; Point to the start of the data (Skip the size byte)
    movzx ecx, bl               ; Load the length to fill
    mov  [ebp-8], ecx           ; save counter
    
.fill_loop:
    mov  ecx, [ebp-8]
    test ecx, ecx
    jz   .fill_done
    
    call rand_num              
    mov  [edi], al              ; Store the low byte into the struct
    inc  edi                    ; Pointer to next slot
    dec  dword [ebp-8]          ; Remaining count -1
    
    ; Check if we still have space left for the high byte.
    mov  ecx, [ebp-8]
    test ecx, ecx
    jz   .fill_loop
    
    mov  [edi], ah              ; Store high byte
    inc  edi
    dec  dword [ebp-8]
    jmp  .fill_loop
    
.fill_done:
    mov  eax, esi               ; Retrive pointer
    jmp  .exit

.fail:
    xor  eax, eax

.exit:
    pop  edi
    pop  esi
    pop  ebx
    leave
    ret


;                           -main-

main:
    push ebp
    mov  ebp, esp
    push ebx
    push esi
    push edi

    mov  ecx, [ebp+8]           ; argc
    cmp  ecx, 1
    jle  .default_mode

    mov  esi, [ebp+12]          ; argv
    mov  ebx, [esi+4]           ; argv[1]

    ; Check for "-I"
    cmp  byte [ebx], '-'
    jne  .check_r
    cmp  byte [ebx+1], 'I'
    jne  .check_r
    cmp  byte [ebx+2], 0
    jne  .check_r
    jmp  .input_mode

.check_r:
    ; Check for "-R"
    cmp  byte [ebx], '-'
    jne  .default_mode
    cmp  byte [ebx+1], 'R'
    jne  .default_mode
    cmp  byte [ebx+2], 0
    jne  .default_mode
    jmp  .random_mode

.default_mode:
    push x_struct
    call print_multi
    add  esp, 4      ; clean stack

    push y_struct
    call print_multi
    add  esp, 4

    push y_struct
    push x_struct
    call add_multi
    add  esp, 8
    test eax, eax
    jz   .done_main

    push eax
    push eax
    call print_multi
    add  esp, 4
    call free
    add  esp, 4
    jmp  .done_main

.input_mode:
    call getmulti ; Reading the first number
    test eax, eax
    jz   .done_main
    mov  esi, eax

    push eax
    call print_multi
    add  esp, 4

    call getmulti ; Reading the second number
    test eax, eax
    jz   .free_first_and_exit
    mov  edi, eax

    push eax
    call print_multi
    add  esp, 4

    push edi
    push esi
    call add_multi
    add  esp, 8
    test eax, eax   ; Check if addition failed
    jz   .free_both_and_exit

    push eax
    push eax
    call print_multi
    add  esp, 4 ; Clean stack (remove print argument)
    call free
    add  esp, 4

    push edi
    call free
    add  esp, 4
    push esi
    call free
    add  esp, 4
    jmp  .done_main

.free_both_and_exit:
    push edi
    call free
    add  esp, 4
.free_first_and_exit:
    push esi
    call free
    add  esp, 4
    jmp  .done_main

.random_mode:
    ; Initialize LFSR state with current time
    push 0
    call time
    add  esp, 4
    
    ; Mix with stack address for more entropy (randomness)
    mov  ebx, esp
    xor  ax, bx
    
    ; Ensure non-zero state
    test ax, ax
    jnz  .state_ok
    mov  ax, 0xACE1    ; If 0, force a non-zero value
    
.state_ok:
    mov  [STATE], ax
    
    ; Generate some initial values to mix the state
    call rand_num
    call rand_num
    call rand_num
    
    call PRmulti
    test eax, eax
    jz   .done_main
    mov  esi, eax

    push eax
    call print_multi
    add  esp, 4

    call PRmulti
    test eax, eax
    jz   .free_first_rand_and_exit
    mov  edi, eax

    push eax
    call print_multi
    add  esp, 4

    push edi
    push esi
    call add_multi
    add  esp, 8
    test eax, eax
    jz   .free_both_rand_and_exit

    push eax
    push eax
    call print_multi
    add  esp, 4
    call free ; the result
    add  esp, 4

    push edi
    call free ; the second
    add  esp, 4 
    push esi
    call free ; the first
    add  esp, 4
    jmp  .done_main

.free_both_rand_and_exit:
    push edi
    call free
    add  esp, 4
.free_first_rand_and_exit:
    push esi
    call free
    add  esp, 4

.done_main:
    xor  eax, eax
    pop  edi
    pop  esi
    pop  ebx
    pop  ebp
    ret