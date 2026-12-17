.section .text
.global _start
_start:
    xor %ebp, %ebp
    mov (%esp), %eax            # argc
    lea 4(%esp), %ecx           # argv
    lea 8(%esp,%eax,4), %edx    # envp (argv + argc + 1; always empty for now)

    and $-16, %esp              # keep the stack 16-byte aligned at the call
    sub $4, %esp                # 4 + three pushes (12) = 16
    push %edx
    push %ecx
    push %eax
    call main

    push %eax                   # exit(main's return value)
    call exit

    mov %eax, %ebx              # exit() should never return; fall back to sys_exit
    mov $1, %eax
    int $0x80
1:  jmp 1b

.section .note.GNU-stack,"",@progbits
