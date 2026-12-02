section .data
    msg db "Hello World!", 10
    len equ $ - msg

section .text
    global _start

_start:
    mov ebx, 5

print_loop:
    mov eax, 1
    mov edi, 1
    mov rsi, msg
    mov edx, len
    syscall

    dec rbx
    jnz print_loop

    mov eax, 60
    xor rdi, rdi
    syscall
